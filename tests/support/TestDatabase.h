#pragma once
// -----------------------------------------------------------------------------
// Testler için ortak veritabanı yardımcıları
// -----------------------------------------------------------------------------
// "inline": Fonksiyon gövdesi başlıkta. Bu başlık birden fazla test dosyasına
// eklendiğinde bağlayıcı (linker) "aynı fonksiyon iki kez tanımlı" hatası
// vermesin diye gerekli.

#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"

#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace apppulse::testing {

inline std::string readTextFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Dosya okunamadı: " + path);
    }
    std::ostringstream content;
    content << in.rdbuf();
    return content.str();
}

// Bellekte, gerçek data/schema.sql ile kurulmuş boş bir veritabanı.
// Değerle döndürmek mümkün, çünkü SqliteDatabase taşınabilir (kopyalanamaz).
inline infrastructure::SqliteDatabase createSchemaDatabase()
{
    infrastructure::SqliteDatabase db(":memory:");
    db.execute(readTextFile(APPPULSE_SCHEMA_PATH));
    return db;
}

// Tek sayı döndüren sorgu (örn. SELECT COUNT(*) ...).
inline std::int64_t queryInt(infrastructure::SqliteDatabase& db, const std::string& sql)
{
    infrastructure::SqliteStatement statement(db, sql);
    if (!statement.step()) {
        throw std::runtime_error("Sorgu satır döndürmedi: " + sql);
    }
    return statement.getInt64(0);
}

} // namespace apppulse::testing
