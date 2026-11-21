#include "infrastructure/SqliteTransaction.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"

#include <sqlite3.h>

namespace apppulse::infrastructure {

SqliteTransaction::SqliteTransaction(SqliteDatabase& database)
    : database_(database)
{
    database_.execute("BEGIN;");
}

SqliteTransaction::~SqliteTransaction()
{
    if (!finished_) {
        // try/catch(...): ROLLBACK da başarısız olabilir (örn. bağlantı kopmuş).
        // Yıkıcıdan istisna kaçmasın diye yutuyoruz. Kötü durumda bile SQLite,
        // bağlantı kapanınca commit edilmemiş işlemi kendisi geri alır.
        try {
            database_.execute("ROLLBACK;");
        } catch (...) {
        }
    }
}

void SqliteTransaction::commit()
{
    if (finished_) {
        throw DatabaseError("Transaction zaten commit edilmiş", SQLITE_MISUSE);
    }
    database_.execute("COMMIT;");
    finished_ = true;   // COMMIT başarısız olursa buraya gelinmez; yıkıcı ROLLBACK dener.
}

} // namespace apppulse::infrastructure
