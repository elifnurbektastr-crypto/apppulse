#include "infrastructure/SqliteDatabase.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteStatement.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using namespace apppulse::infrastructure;

namespace {

std::string readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Dosya okunamadı: " + path);
    }
    std::ostringstream content;
    content << in.rdbuf();
    return content.str();
}

std::int64_t queryCount(SqliteDatabase& db, const std::string& sql)
{
    SqliteStatement statement(db, sql);
    statement.step();
    return statement.getInt64(0);
}

} // namespace

// --- Temel işlemler ----------------------------------------------------------------

TEST(SqliteDatabaseTest, ExecuteAndLastInsertRowId)
{
    SqliteDatabase db(":memory:");
    db.execute("CREATE TABLE t (id INTEGER PRIMARY KEY, name TEXT);");
    db.execute("INSERT INTO t (name) VALUES ('a'); INSERT INTO t (name) VALUES ('b');");

    EXPECT_EQ(2, db.lastInsertRowId());
    EXPECT_EQ(2, queryCount(db, "SELECT COUNT(*) FROM t"));
}

TEST(SqliteDatabaseTest, ChangesReportsAffectedRows)
{
    SqliteDatabase db(":memory:");
    db.execute("CREATE TABLE t (v INTEGER); INSERT INTO t VALUES (1), (2), (3);");
    db.execute("UPDATE t SET v = 0 WHERE v > 1;");
    EXPECT_EQ(2, db.changes());
}

TEST(SqliteDatabaseTest, InvalidSqlThrowsWithSqliteMessage)
{
    SqliteDatabase db(":memory:");
    try {
        db.execute("SELEC 1;");
        FAIL() << "DatabaseError bekleniyordu";
    } catch (const DatabaseError& e) {
        EXPECT_NE(std::string(e.what()).find("syntax error"), std::string::npos) << e.what();
        EXPECT_FALSE(e.isConstraintViolation());
    }
}

TEST(SqliteDatabaseTest, ForeignKeysAreEnforced)
{
    // SQLite'ta yabancı anahtar denetimi varsayılan olarak KAPALI.
    // SqliteDatabase onu her bağlantıda açıyor; bu test bunu doğrular.
    SqliteDatabase db(":memory:");
    db.execute("CREATE TABLE parent (id INTEGER PRIMARY KEY);"
               "CREATE TABLE child (parent_id INTEGER NOT NULL REFERENCES parent(id));");
    try {
        db.execute("INSERT INTO child VALUES (42);");   // 42 numaralı parent yok
        FAIL() << "Yabancı anahtar ihlali bekleniyordu";
    } catch (const DatabaseError& e) {
        EXPECT_TRUE(e.isConstraintViolation()) << e.what();
    }
}

// --- Gerçek şema --------------------------------------------------------------------

TEST(SqliteDatabaseTest, ProjectSchemaLoads)
{
    // data/schema.sql gerçekten SQLite'ta çalışıyor mu? Yazım hatası varsa burada yakalanır.
    SqliteDatabase db(":memory:");
    ASSERT_NO_THROW(db.execute(readFile(APPPULSE_SCHEMA_PATH)));

    // organization, application, module, task_attempt, task_baseline, issue,
    // usage_event, intervention, assumption, confidence_weight
    EXPECT_EQ(10, queryCount(db, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table'"));
}

TEST(SqliteDatabaseTest, SchemaCheckConstraintsMatchDomainRules)
{
    // Şemadaki tek-tablo kalıtımı kısıtı (Karar 4): FRICTION satırında
    // workaround alanları dolu olamaz. Domain'deki kuralın veritabanı karşılığı.
    SqliteDatabase db(":memory:");
    db.execute(readFile(APPPULSE_SCHEMA_PATH));
    db.execute(
        "INSERT INTO organization (id, name) VALUES (1, 'Demo A.Ş.');"
        "INSERT INTO application (id, organization_id, name) VALUES (1, 1, 'ERP');"
        "INSERT INTO module (id, application_id, name) VALUES (1, 1, 'Stok');"
        "INSERT INTO task_attempt (id, module_id, task_type, user_code, started_at, ended_at, outcome)"
        "  VALUES (1, 1, 'stok_guncelleme', 'u1', '2026-11-18T09:30:00', '2026-11-18T10:00:00',"
        "          'BASKA_YOLDA_TAMAMLANDI');");

    // Geçerli FRICTION satırı kabul edilmeli.
    EXPECT_NO_THROW(db.execute(
        "INSERT INTO usage_event (task_attempt_id, event_type, occurred_at, data_source,"
        "                         friction_kind, severity, retry_count)"
        "  VALUES (1, 'FRICTION', '2026-11-18T09:35:00', 'OTOMATIK', 'HATA', 2, 3);"));

    // FRICTION satırına alt_tool yazmak kısıtı ihlal eder.
    try {
        db.execute(
            "INSERT INTO usage_event (task_attempt_id, event_type, occurred_at, data_source,"
            "                         friction_kind, alt_tool)"
            "  VALUES (1, 'FRICTION', '2026-11-18T09:35:00', 'OTOMATIK', 'HATA', 'Excel');");
        FAIL() << "CHECK ihlali bekleniyordu";
    } catch (const DatabaseError& e) {
        EXPECT_TRUE(e.isConstraintViolation()) << e.what();
    }
}

// --- RAII: dosya veritabanı ve kaynak yönetimi ----------------------------------------

TEST(SqliteDatabaseTest, FileDatabasePersistsAfterObjectIsDestroyed)
{
    const std::string path = std::string(APPPULSE_TEST_TMP_DIR) + "/raii_test.db";
    std::filesystem::remove(path);   // önceki çalıştırmadan kalmışsa

    {
        SqliteDatabase db(path);
        db.execute("CREATE TABLE t (v TEXT); INSERT INTO t VALUES ('kalıcı');");
    }   // <- yıkıcı burada çalıştı, bağlantı kapandı

    {
        SqliteDatabase reopened(path);   // aynı dosyayı yeniden aç
        EXPECT_EQ(1, queryCount(reopened, "SELECT COUNT(*) FROM t"));
    }

    // Bağlantı kapalı olduğu için dosya silinebilir olmalı. Windows açık dosyayı
    // silmeye izin vermez; bu satır yıkıcının bağlantıyı GERÇEKTEN kapattığını da kanıtlar.
    EXPECT_TRUE(std::filesystem::remove(path));
}

TEST(SqliteDatabaseTest, OpeningInMissingDirectoryThrows)
{
    const std::string path = std::string(APPPULSE_TEST_TMP_DIR) + "/olmayan_klasor/x.db";
    EXPECT_THROW(SqliteDatabase db(path), DatabaseError);
}

TEST(SqliteDatabaseTest, MoveTransfersTheConnection)
{
    SqliteDatabase original(":memory:");
    original.execute("CREATE TABLE t (v INTEGER);");

    SqliteDatabase moved = std::move(original);
    EXPECT_NO_THROW(moved.execute("INSERT INTO t VALUES (1);"));   // aynı bağlantı, tablo orada

    // Taşınmış nesne boştur; kullanılırsa çökme değil, anlamlı hata.
    EXPECT_EQ(nullptr, original.handle());
    EXPECT_THROW(original.execute("SELECT 1;"), DatabaseError);
}

TEST(SqliteDatabaseTest, CopyIsForbiddenMoveIsNoexcept)
{
    static_assert(!std::is_copy_constructible_v<SqliteDatabase>,
                  "Bağlantı kopyalanamamalı (çifte kapatma riski)");
    static_assert(std::is_nothrow_move_constructible_v<SqliteDatabase>,
                  "Taşıma noexcept olmalı (kaplarda güvenle kullanılabilmesi için)");
    SUCCEED();
}
