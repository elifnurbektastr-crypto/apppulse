#include "infrastructure/SqliteStatement.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"

#include <sqlite3.h>

#include <algorithm>
#include <cctype>
#include <limits>

namespace apppulse::infrastructure {

namespace {

// Metin yalnızca boşluk/noktalı virgülden mi oluşuyor? (ikinci ifade var mı denetimi)
bool isOnlyWhitespaceOrSemicolons(const char* text)
{
    const std::string_view rest(text);
    return std::all_of(rest.begin(), rest.end(), [](char c) {
        return c == ';' || std::isspace(static_cast<unsigned char>(c)) != 0;
    });
}

} // namespace (anonim)

void SqliteStatement::StatementDeleter::operator()(sqlite3_stmt* statement) const noexcept
{
    sqlite3_finalize(statement);   // nullptr ile çağırmak güvenli
}

SqliteStatement::SqliteStatement(SqliteDatabase& database, std::string_view sql)
    : db_(database.handle())
{
    if (db_ == nullptr) {
        throw DatabaseError("Veritabanı bağlantısı yok (nesne taşınmış olabilir)", SQLITE_MISUSE);
    }
    if (sql.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw DatabaseError("SQL metni çok uzun", SQLITE_TOOBIG);
    }

    sqlite3_stmt* raw = nullptr;
    const char* tail = nullptr;   // SQLite, ilk ifadenin bittiği yeri buraya yazar
    const int rc = sqlite3_prepare_v2(db_, sql.data(), static_cast<int>(sql.size()), &raw, &tail);

    // Hemen unique_ptr'a veriyoruz: Bundan sonra hangi satırda istisna fırlarsa
    // fırlasın, sorgu nesnesi otomatik sonlandırılır. (Elle try/catch gerekmiyor.)
    stmt_.reset(raw);

    if (rc != SQLITE_OK) {
        throw DatabaseError(std::string("SQL hazırlanamadı: ") + sqlite3_errmsg(db_)
                            + " | SQL: " + std::string(sql),
                            sqlite3_extended_errcode(db_));
    }
    if (!stmt_) {
        // Yalnızca boşluk ya da yorum içeren SQL: SQLite hata vermez ama sorgu da üretmez.
        throw DatabaseError("SQL metni boş", SQLITE_MISUSE);
    }
    // tail, sql'in içini gösterir; sql string_view olduğu için sonunda '\0'
    // olmayabilir. Kalan kısmı uzunluğuyla birlikte kontrol ediyoruz.
    const std::size_t consumed = static_cast<std::size_t>(tail - sql.data());
    const std::string remaining(sql.substr(consumed));
    if (!isOnlyWhitespaceOrSemicolons(remaining.c_str())) {
        // İkinci ifadeyi sessizce yok saymak yerine reddediyoruz: Çalıştığını
        // sandığımız SQL'in bir kısmı hiç çalışmamış olurdu.
        throw DatabaseError("SqliteStatement tek bir SQL ifadesi alır; birden fazla ifade için "
                            "SqliteDatabase::execute kullanın", SQLITE_MISUSE);
    }
}

// --- Bağlama -----------------------------------------------------------------------

void SqliteStatement::checkBind(int resultCode, int index) const
{
    if (resultCode != SQLITE_OK) {
        throw DatabaseError("Değer bağlanamadı (parametre " + std::to_string(index) + "): "
                            + sqlite3_errmsg(db_), resultCode);
    }
}

void SqliteStatement::bind(int index, int value)
{
    bind(index, static_cast<std::int64_t>(value));
}

void SqliteStatement::bind(int index, std::int64_t value)
{
    checkBind(sqlite3_bind_int64(stmt_.get(), index, value), index);
}

void SqliteStatement::bind(int index, double value)
{
    checkBind(sqlite3_bind_double(stmt_.get(), index, value), index);
}

void SqliteStatement::bind(int index, std::string_view value)
{
    if (value.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw DatabaseError("Metin çok uzun (parametre " + std::to_string(index) + ")", SQLITE_TOOBIG);
    }
    // İnce nokta 1: Boş string_view'un data() işaretçisi nullptr olabilir ve SQLite
    // nullptr metni NULL olarak kaydeder. Ama "" ile NULL farklı şeyler!
    // Bu yüzden boşsa geçerli bir "" işaretçisi veriyoruz.
    const char* data = value.data() != nullptr ? value.data() : "";
    // İnce nokta 2: SQLITE_TRANSIENT = "metnin kopyasını al". string_view'un
    // gösterdiği metin step() çağrılmadan yok olabilir; kopya güvenli olandır.
    checkBind(sqlite3_bind_text(stmt_.get(), index, data, static_cast<int>(value.size()),
                                SQLITE_TRANSIENT),
              index);
}

void SqliteStatement::bindNull(int index)
{
    checkBind(sqlite3_bind_null(stmt_.get(), index), index);
}

// --- Çalıştırma ------------------------------------------------------------------

bool SqliteStatement::step()
{
    const int rc = sqlite3_step(stmt_.get());
    if (rc == SQLITE_ROW) {
        hasRow_ = true;
        return true;
    }
    hasRow_ = false;
    if (rc == SQLITE_DONE) {
        return false;
    }
    throw DatabaseError(std::string("SQL çalıştırılamadı: ") + sqlite3_errmsg(db_),
                        sqlite3_extended_errcode(db_));
}

void SqliteStatement::reset()
{
    // sqlite3_reset, bir önceki step() hatalıysa o hatanın kodunu tekrar döndürür;
    // o hata zaten step() içinde istisna olarak bildirildi, burada yok sayıyoruz.
    sqlite3_reset(stmt_.get());
    sqlite3_clear_bindings(stmt_.get());
    hasRow_ = false;
}

// --- Sütun okuma ---------------------------------------------------------------

void SqliteStatement::requireColumn(int column) const
{
    // SQLite, satır yokken ya da geçersiz sütunda okumayı "tanımsız davranış"
    // sayar (rastgele değer dönebilir). Sessiz yanlış veri yerine açık hata.
    if (!hasRow_) {
        throw DatabaseError("Okunacak satır yok: önce step() true dönmeli", SQLITE_MISUSE);
    }
    if (column < 0 || column >= sqlite3_column_count(stmt_.get())) {
        throw DatabaseError("Geçersiz sütun indeksi: " + std::to_string(column), SQLITE_RANGE);
    }
}

void SqliteStatement::requireNotNull(int column) const
{
    if (isNull(column)) {
        const char* name = sqlite3_column_name(stmt_.get(), column);
        throw DatabaseError(std::string("Beklenmeyen NULL değer, sütun: ") + (name ? name : "?"),
                            SQLITE_MISMATCH);
    }
}

bool SqliteStatement::isNull(int column) const
{
    requireColumn(column);
    return sqlite3_column_type(stmt_.get(), column) == SQLITE_NULL;
}

std::int64_t SqliteStatement::getInt64(int column) const
{
    requireNotNull(column);
    return sqlite3_column_int64(stmt_.get(), column);
}

double SqliteStatement::getDouble(int column) const
{
    requireNotNull(column);
    return sqlite3_column_double(stmt_.get(), column);
}

std::string SqliteStatement::getText(int column) const
{
    requireNotNull(column);
    // SQLite metni "const unsigned char*" olarak verir (UTF-8 baytları).
    // reinterpret_cast: aynı baytlara char olarak bakmak. Uzunluğu ayrıca
    // alıyoruz ki metnin içinde '\0' olsa bile tamamı okunabilsin.
    const auto* text = reinterpret_cast<const char*>(sqlite3_column_text(stmt_.get(), column));
    const int length = sqlite3_column_bytes(stmt_.get(), column);
    return std::string(text, static_cast<std::size_t>(length));
}

std::optional<std::int64_t> SqliteStatement::getOptionalInt64(int column) const
{
    if (isNull(column)) {
        return std::nullopt;
    }
    return getInt64(column);
}

std::optional<double> SqliteStatement::getOptionalDouble(int column) const
{
    if (isNull(column)) {
        return std::nullopt;
    }
    return getDouble(column);
}

std::optional<std::string> SqliteStatement::getOptionalText(int column) const
{
    if (isNull(column)) {
        return std::nullopt;
    }
    return getText(column);
}

} // namespace apppulse::infrastructure
