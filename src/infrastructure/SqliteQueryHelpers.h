#pragma once
// -----------------------------------------------------------------------------
// SqliteQueryHelpers - repository'lerin ortak sorgu kalıpları (yalnızca altyapı içi)
// -----------------------------------------------------------------------------
// Her repository'de aynı üç kalıp tekrar ediyordu:
//   1) "Sorguyu çalıştır, her satırı nesneye çevir, listeye ekle"
//   2) "id ile tek kayıt bul; yoksa boş döndür"
//   3) "UPDATE sonrası hiç satır değişmediyse kayıt yok demektir"
//
// Şablon (template) neden? Kalıp aynı, sadece üretilen nesnenin tipi
// (Organization, Issue...) ve satırı nesneye çeviren fonksiyon değişiyor.
// 'RowReader' herhangi bir çağrılabilir şey olabilir: fonksiyon ya da lambda.

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace apppulse::infrastructure::detail {

// 1) Tüm satırları oku. 'parameter' doluysa ilk ?'e bağlanır.
template <typename T, typename RowReader>
std::vector<T> queryList(SqliteDatabase& database, const std::string& sql,
                         std::optional<std::int64_t> parameter, RowReader readRow)
{
    SqliteStatement statement(database, sql);
    if (parameter.has_value()) {
        statement.bind(1, *parameter);
    }
    std::vector<T> result;
    while (statement.step()) {
        result.push_back(readRow(statement));
    }
    return result;
}

// 2) Tek kayıt: bulunamazsa boş optional.
template <typename T, typename RowReader>
std::optional<T> queryOne(SqliteDatabase& database, const std::string& sql,
                          std::int64_t id, RowReader readRow)
{
    std::vector<T> rows = queryList<T>(database, sql, id, readRow);
    if (rows.empty()) {
        return std::nullopt;
    }
    return std::move(rows.front());
}

// 3) UPDATE ... WHERE id = ? hiçbir satırı değiştirmediyse o id'de kayıt yok.
// Sessizce "güncellendi" saymak, kullanıcının değişikliğinin kaybolması demektir.
// Not: Bu durum için SQLite'ın özel bir hata kodu yok; kodu -1 veriyoruz.
inline void requireUpdated(SqliteDatabase& database, const std::string& what, std::int64_t id)
{
    if (database.changes() == 0) {
        throw DatabaseError(what + " bulunamadı, güncellenemedi (id: " + std::to_string(id) + ")", -1);
    }
}

} // namespace apppulse::infrastructure::detail
