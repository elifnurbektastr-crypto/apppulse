#include "infrastructure/SqliteTransaction.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <stdexcept>

using namespace apppulse::infrastructure;
using apppulse::testing::queryInt;

class SqliteTransactionTest : public ::testing::Test {
protected:
    SqliteTransactionTest()
        : db_(":memory:")
    {
        db_.execute("CREATE TABLE t (v INTEGER);");
    }

    std::int64_t rowCount() { return queryInt(db_, "SELECT COUNT(*) FROM t"); }

    SqliteDatabase db_;
};

TEST_F(SqliteTransactionTest, CommitMakesChangesPermanent)
{
    {
        SqliteTransaction tx(db_);
        db_.execute("INSERT INTO t VALUES (1), (2);");
        tx.commit();
    }
    EXPECT_EQ(2, rowCount());
}

TEST_F(SqliteTransactionTest, LeavingScopeWithoutCommitRollsBack)
{
    {
        SqliteTransaction tx(db_);
        db_.execute("INSERT INTO t VALUES (1);");
        // commit() yok -> yıkıcı ROLLBACK yapar
    }
    EXPECT_EQ(0, rowCount());
}

TEST_F(SqliteTransactionTest, ExceptionInsideRollsBackEverything)
{
    // Asıl kullanım senaryosu: İşin ortasında hata çıkarsa yarım kalan
    // değişiklikler veritabanında kalmamalı.
    try {
        SqliteTransaction tx(db_);
        db_.execute("INSERT INTO t VALUES (1);");
        throw std::runtime_error("işin ortasında hata");
        // tx.commit();  <- hiç ulaşılmaz
    } catch (const std::runtime_error&) {
        // istisna yakalandığında tx çoktan yok edildi ve ROLLBACK yapıldı
    }
    EXPECT_EQ(0, rowCount());
}

TEST_F(SqliteTransactionTest, DoubleCommitThrows)
{
    SqliteTransaction tx(db_);
    tx.commit();
    EXPECT_THROW(tx.commit(), DatabaseError);
}

TEST_F(SqliteTransactionTest, DatabaseIsUsableAfterRollback)
{
    {
        SqliteTransaction tx(db_);
        db_.execute("INSERT INTO t VALUES (1);");
    }
    // Geri alma sonrası yeni bir transaction sorunsuz açılabilmeli
    // (önceki işlem gerçekten kapatılmış olmalı).
    SqliteTransaction tx(db_);
    db_.execute("INSERT INTO t VALUES (7);");
    tx.commit();
    EXPECT_EQ(1, rowCount());
}

// --- Tampon 17b: iç içe kullanım (SAVEPOINT) ---------------------------------------------

TEST_F(SqliteTransactionTest, NestedCommitJoinsTheOuterTransaction)
{
    {
        SqliteTransaction outer(db_);
        db_.execute("INSERT INTO t VALUES (1);");
        {
            SqliteTransaction inner(db_);   // BEGIN değil SAVEPOINT (iç içe BEGIN hata verirdi)
            db_.execute("INSERT INTO t VALUES (2);");
            inner.commit();
        }
        outer.commit();
    }
    EXPECT_EQ(2, rowCount());
}

TEST_F(SqliteTransactionTest, OuterRollbackAlsoUndoesCommittedInnerWork)
{
    // CSV içe aktarmanın "ya hepsi ya hiçbiri" güvencesi: Depoların kendi işlemleri commit
    // edilmiş olsa bile dış işlem geri alınırsa hiçbir şey kalmaz.
    {
        SqliteTransaction outer(db_);
        {
            SqliteTransaction inner(db_);
            db_.execute("INSERT INTO t VALUES (1);");
            inner.commit();
        }
    }
    EXPECT_EQ(0, rowCount());
}

TEST_F(SqliteTransactionTest, InnerRollbackKeepsTheOuterWork)
{
    {
        SqliteTransaction outer(db_);
        db_.execute("INSERT INTO t VALUES (1);");
        {
            SqliteTransaction inner(db_);
            db_.execute("INSERT INTO t VALUES (2);");
        }   // iç kısım geri alındı
        outer.commit();
    }
    EXPECT_EQ(1, rowCount());
}
