#include "infrastructure/SqliteDatabase.h"

#include "infrastructure/DatabaseError.h"

#include <sqlite3.h>

#include <utility>

namespace apppulse::infrastructure {

SqliteDatabase::SqliteDatabase(const std::string& path)
{
    sqlite3* raw = nullptr;
    const int rc = sqlite3_open_v2(path.c_str(), &raw,
                                   SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    if (rc != SQLITE_OK) {
        // SQLite, açılış başarısız olsa bile çoğu zaman bir bağlantı nesnesi
        // ayırır (hata mesajını taşımak için). Onu da kapatmalıyız.
        const std::string reason = raw ? sqlite3_errmsg(raw) : "bellek ayrılamadı";
        sqlite3_close_v2(raw);   // nullptr ile çağırmak güvenli
        throw DatabaseError("Veritabanı açılamadı (" + path + "): " + reason, rc);
    }
    db_ = raw;

    // ÖNEMLİ C++ KURALI: Kurucu istisna fırlatırsa nesne "hiç oluşmamış" sayılır
    // ve YIKICI ÇAĞRILMAZ. Aşağıdaki execute hata verirse, az önce açtığımız
    // bağlantıyı yıkıcı kapatmayacak; bu yüzden burada elle kapatıp istisnayı
    // yeniden fırlatıyoruz. (SqliteStatement'taki unique_ptr yaklaşımında bu
    // sorun yok: Tamamen oluşmuş ÜYE nesnelerin yıkıcıları yine de çalışır.)
    try {
        execute("PRAGMA foreign_keys = ON;");
    } catch (...) {
        close();
        throw;   // aynı istisnayı yukarı ilet
    }
}

SqliteDatabase::~SqliteDatabase()
{
    close();
}

SqliteDatabase::SqliteDatabase(SqliteDatabase&& other) noexcept
    // std::exchange(x, yeni): x'in eski değerini döndürür ve x'e 'yeni'yi yazar.
    // Yani: bağlantıyı al, diğer nesneyi boşalt. Tek satırda sahiplik devri.
    : db_(std::exchange(other.db_, nullptr))
{
}

SqliteDatabase& SqliteDatabase::operator=(SqliteDatabase&& other) noexcept
{
    if (this != &other) {      // kendine taşıma (a = std::move(a)) koruması
        close();               // önce kendi eski bağlantımızı bırak
        db_ = std::exchange(other.db_, nullptr);
    }
    return *this;
}

void SqliteDatabase::close() noexcept
{
    if (db_ != nullptr) {
        // Neden sqlite3_close değil de _v2? Kapatılmamış sorgu (statement)
        // varken sqlite3_close başarısız olur ve bağlantı açık kalır.
        // _v2 ise bağlantıyı "kapanacak" olarak işaretler ve son sorgu
        // sonlandırıldığında kapatır. Böylece sıralama hatası sızıntıya dönüşmez.
        sqlite3_close_v2(db_);
        db_ = nullptr;
    }
}

void SqliteDatabase::requireOpen() const
{
    if (db_ == nullptr) {
        throw DatabaseError("Veritabanı bağlantısı yok (nesne taşınmış olabilir)", SQLITE_MISUSE);
    }
}

void SqliteDatabase::execute(const std::string& sql)
{
    requireOpen();
    char* errorMessage = nullptr;
    const int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errorMessage);
    if (rc != SQLITE_OK) {
        // SQLite'ın ayırdığı mesaj belleğini sqlite3_free ile bırakmalıyız.
        // Önce std::string'e kopyalıyoruz, sonra serbest bırakıyoruz.
        const std::string reason = errorMessage ? errorMessage : sqlite3_errmsg(db_);
        sqlite3_free(errorMessage);
        throw DatabaseError("SQL çalıştırılamadı: " + reason, sqlite3_extended_errcode(db_));
    }
}

std::int64_t SqliteDatabase::lastInsertRowId() const
{
    requireOpen();
    return sqlite3_last_insert_rowid(db_);
}

int SqliteDatabase::changes() const
{
    requireOpen();
    return sqlite3_changes(db_);
}

} // namespace apppulse::infrastructure
