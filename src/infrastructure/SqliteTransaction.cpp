#include "infrastructure/SqliteTransaction.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"

#include <sqlite3.h>

namespace apppulse::infrastructure {

SqliteTransaction::SqliteTransaction(SqliteDatabase& database)
    : database_(database)
{
    // sqlite3_get_autocommit == 0: Bağlantıda zaten açık bir işlem var -> kayıt noktası.
    if (sqlite3_get_autocommit(database_.handle()) == 0) {
        static int counter = 0;   // ad yalnızca okunurluk için benzersiz; tek iş parçacığı
        savepoint_ = "apppulse_sp_" + std::to_string(++counter);
        database_.execute("SAVEPOINT " + savepoint_ + ";");
    } else {
        database_.execute("BEGIN;");
    }
}

SqliteTransaction::~SqliteTransaction()
{
    if (!finished_) {
        // try/catch(...): ROLLBACK da başarısız olabilir (örn. bağlantı kopmuş).
        // Yıkıcıdan istisna kaçmasın diye yutuyoruz. Kötü durumda bile SQLite,
        // bağlantı kapanınca commit edilmemiş işlemi kendisi geri alır.
        try {
            if (savepoint_.empty()) {
                database_.execute("ROLLBACK;");
            } else {
                // ROLLBACK TO yalnızca geri sarar; kayıt noktasını kapatmak için RELEASE de gerekir.
                database_.execute("ROLLBACK TO " + savepoint_ + "; RELEASE " + savepoint_ + ";");
            }
        } catch (...) {
        }
    }
}

void SqliteTransaction::commit()
{
    if (finished_) {
        throw DatabaseError("Transaction zaten commit edilmiş", SQLITE_MISUSE);
    }
    database_.execute(savepoint_.empty() ? std::string("COMMIT;") : "RELEASE " + savepoint_ + ";");
    finished_ = true;   // COMMIT başarısız olursa buraya gelinmez; yıkıcı ROLLBACK dener.
}

} // namespace apppulse::infrastructure
