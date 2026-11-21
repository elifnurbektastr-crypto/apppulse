#pragma once
// -----------------------------------------------------------------------------
// DatabaseError - veritabanı işlemlerindeki hatalar
// -----------------------------------------------------------------------------
// DomainError'dan neden ayrı? Anlamları farklı:
//   DomainError   = "Bu veri iş kurallarına aykırı" (örn. oran 1,2)
//   DatabaseError = "Veritabanıyla konuşurken sorun çıktı" (dosya açılamadı,
//                   SQL hatalı, kısıt ihlali, disk dolu...)
// UI ikisini ayrı yakalayıp farklı mesaj gösterebilir. Ayrıca DomainError
// domain katmanında, DatabaseError altyapı katmanında durur; domain'in SQLite'tan
// haberi bile olmamalı.

#include <stdexcept>
#include <string>

namespace apppulse::infrastructure {

class DatabaseError : public std::runtime_error {
public:
    // sqliteCode: SQLite'ın "genişletilmiş" hata kodu (örn. UNIQUE ihlali 2067).
    DatabaseError(const std::string& message, int sqliteCode);

    int sqliteCode() const noexcept { return sqliteCode_; }

    // Kısıt ihlali mi? (UNIQUE, CHECK, FOREIGN KEY, NOT NULL)
    // Repository'ler bunu "geçersiz veri" ile "sistem hatası"nı ayırmak için kullanacak.
    // sqlite3.h'yi başlığa sokmamak için kod karşılaştırması .cpp içinde.
    bool isConstraintViolation() const noexcept;

private:
    int sqliteCode_;
};

} // namespace apppulse::infrastructure
