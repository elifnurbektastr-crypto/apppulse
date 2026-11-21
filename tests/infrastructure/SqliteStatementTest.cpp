#include "infrastructure/SqliteStatement.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

using namespace apppulse::infrastructure;

// TEST_F ve "fixture": Her test başlamadan önce kurucu çalışır ve temiz bir
// veritabanı hazırlar. Testler birbirini etkilemez (her biri kendi :memory:
// veritabanını alır), ortak hazırlık kodu da tekrar edilmez.
class SqliteStatementTest : public ::testing::Test {
protected:
    SqliteStatementTest()
        : db_(":memory:")
    {
        db_.execute("CREATE TABLE t ("
                    "  id INTEGER PRIMARY KEY,"
                    "  n  INTEGER,"
                    "  x  REAL,"
                    "  s  TEXT,"
                    "  u  TEXT UNIQUE"
                    ");");
    }

    SqliteDatabase db_;
};

TEST_F(SqliteStatementTest, RoundTripsAllTypes)
{
    SqliteStatement insert(db_, "INSERT INTO t (n, x, s) VALUES (?, ?, ?)");
    insert.bind(1, std::int64_t{9'000'000'000});         // int (32 bit) sınırının üstünde
    insert.bind(2, 1.33);
    insert.bind(3, std::string("Çalışan şüphesi: ğüşıöç İ"));
    EXPECT_FALSE(insert.step());                         // INSERT satır döndürmez

    SqliteStatement select(db_, "SELECT n, x, s FROM t");
    ASSERT_TRUE(select.step());
    EXPECT_EQ(9'000'000'000, select.getInt64(0));
    EXPECT_DOUBLE_EQ(1.33, select.getDouble(1));
    EXPECT_EQ("Çalışan şüphesi: ğüşıöç İ", select.getText(2));   // UTF-8 bozulmadan
    EXPECT_FALSE(select.step());                         // başka satır yok
}

TEST_F(SqliteStatementTest, OptionalBindsNullOrValue)
{
    SqliteStatement insert(db_, "INSERT INTO t (n, x, s) VALUES (?, ?, ?)");
    insert.bind(1, std::optional<int>{});                // boş -> NULL
    insert.bind(2, std::optional<double>{2.5});          // dolu -> değer
    insert.bind(3, std::optional<std::string>{});
    insert.step();

    SqliteStatement select(db_, "SELECT n, x, s FROM t");
    ASSERT_TRUE(select.step());
    EXPECT_TRUE(select.isNull(0));
    EXPECT_FALSE(select.getOptionalInt64(0).has_value());
    EXPECT_EQ(std::optional<double>{2.5}, select.getOptionalDouble(1));
    EXPECT_FALSE(select.getOptionalText(2).has_value());
}

TEST_F(SqliteStatementTest, EmptyStringIsNotNull)
{
    // "" (boş metin) ile NULL (değer yok) farklıdır; karıştırılmamalı.
    SqliteStatement insert(db_, "INSERT INTO t (s) VALUES (?)");
    insert.bind(1, std::string_view{});
    insert.step();

    SqliteStatement select(db_, "SELECT s FROM t");
    ASSERT_TRUE(select.step());
    EXPECT_FALSE(select.isNull(0));
    EXPECT_EQ("", select.getText(0));
}

TEST_F(SqliteStatementTest, ResetAllowsReuseAndStepIteratesRows)
{
    // Aynı hazırlanmış sorguyu tekrar kullanmak: SQL bir kez derlenir.
    SqliteStatement insert(db_, "INSERT INTO t (n) VALUES (?)");
    for (int value : {10, 20, 30}) {
        insert.reset();
        insert.bind(1, value);
        insert.step();
    }

    SqliteStatement select(db_, "SELECT n FROM t ORDER BY n");
    std::vector<std::int64_t> values;
    while (select.step()) {
        values.push_back(select.getInt64(0));
    }
    EXPECT_EQ((std::vector<std::int64_t>{10, 20, 30}), values);
}

TEST_F(SqliteStatementTest, BindingPreventsSqlInjection)
{
    // Kötü niyetli metin, bind ile verildiğinde SQL kodu olarak ÇALIŞMAZ;
    // olduğu gibi veri olarak saklanır ve tablo yerinde kalır.
    const std::string malicious = "x'); DROP TABLE t; --";
    SqliteStatement insert(db_, "INSERT INTO t (s) VALUES (?)");
    insert.bind(1, malicious);
    insert.step();

    SqliteStatement select(db_, "SELECT s FROM t");
    ASSERT_TRUE(select.step());                          // tablo hâlâ var
    EXPECT_EQ(malicious, select.getText(0));             // metin aynen saklanmış
}

TEST_F(SqliteStatementTest, ConstraintViolationOnStepThrows)
{
    SqliteStatement insert(db_, "INSERT INTO t (u) VALUES (?)");
    insert.bind(1, "aynı");
    insert.step();

    insert.reset();
    insert.bind(1, "aynı");                              // UNIQUE ihlali
    try {
        insert.step();
        FAIL() << "DatabaseError bekleniyordu";
    } catch (const DatabaseError& e) {
        EXPECT_TRUE(e.isConstraintViolation()) << e.what();
    }
}

TEST_F(SqliteStatementTest, InvalidSqlThrowsOnPrepare)
{
    try {
        SqliteStatement statement(db_, "SELECT * FROM olmayan_tablo");
        FAIL() << "DatabaseError bekleniyordu";
    } catch (const DatabaseError& e) {
        // Mesaj hem sebebi hem de SQL'i içermeli: hata ayıklamayı kolaylaştırır.
        EXPECT_NE(std::string(e.what()).find("olmayan_tablo"), std::string::npos) << e.what();
    }
}

TEST_F(SqliteStatementTest, RejectsMultipleStatementsAndEmptySql)
{
    // İkinci ifadeyi sessizce atlamak yerine reddediyoruz.
    EXPECT_THROW(SqliteStatement(db_, "SELECT 1; DELETE FROM t"), DatabaseError);
    EXPECT_THROW(SqliteStatement(db_, "   "), DatabaseError);
    // Sondaki noktalı virgül ve boşluk sorun değil.
    EXPECT_NO_THROW(SqliteStatement(db_, "SELECT 1;  "));
}

TEST_F(SqliteStatementTest, ReadingNullAsRequiredValueThrows)
{
    // Zorunlu okuma NULL'da sessizce 0 döndürmez: eksik veri sahte ölçüme dönüşmemeli.
    db_.execute("INSERT INTO t (n) VALUES (NULL);");
    SqliteStatement select(db_, "SELECT n FROM t");
    ASSERT_TRUE(select.step());
    EXPECT_THROW(select.getInt64(0), DatabaseError);
}

TEST_F(SqliteStatementTest, InvalidReadsAndBindsThrow)
{
    SqliteStatement select(db_, "SELECT n FROM t WHERE n = ?");
    EXPECT_THROW(select.bind(2, 1), DatabaseError);      // yalnızca 1 parametre var
    EXPECT_THROW(select.getInt64(0), DatabaseError);     // henüz step() yok

    db_.execute("INSERT INTO t (n) VALUES (5);");
    select.bind(1, 5);
    ASSERT_TRUE(select.step());
    EXPECT_THROW(select.getInt64(1), DatabaseError);     // sorguda tek sütun var
}

TEST_F(SqliteStatementTest, RuleOfZeroGivesCorrectCopyAndMoveRules)
{
    // Hiçbirini elle yazmadık; unique_ptr üyesi sayesinde derleyici doğru karar verdi.
    static_assert(!std::is_copy_constructible_v<SqliteStatement>);
    static_assert(std::is_move_constructible_v<SqliteStatement>);
    SUCCEED();
}
