#pragma once
// -----------------------------------------------------------------------------
// SqliteDatabase - SQLite bağlantısının RAII sarmalayıcısı
// -----------------------------------------------------------------------------
// RAII nedir? "Resource Acquisition Is Initialization": Kaynak (dosya, bağlantı,
// bellek) nesnenin KURUCUSUNDA alınır, YIKICISINDA bırakılır. C++ yıkıcının
// her durumda çalışmasını garanti eder: fonksiyon normal bitse de, ortada
// istisna fırlasa da. Böylece "bağlantıyı kapatmayı unuttum" hatası imkânsızlaşır:
//
//     {
//         SqliteDatabase db("apppulse.db");   // bağlantı açıldı
//         db.execute("...");                  // istisna fırlasa bile...
//     }                                       // ...burada bağlantı KESİN kapanır
//
// Karar 5: Qt SQL yerine sqlite3 C API + kendi sarmalayıcımız. Neden?
//   Altyapı Qt'den bağımsız kalır ve RAII'yi kendimiz, somut olarak gösteririz.
//
// Bu sınıf RAII'yi "elle" uygular: yıkıcı, kopya ve taşıma işlemleri açıkça
// yazılı (Rule of Five). SqliteStatement aynı işi unique_ptr ile yapar
// (Rule of Zero); ikisini karşılaştırmak öğretici.

#include <cstdint>
#include <string>

// İleri bildirim: sqlite3.h'yi buraya eklemiyoruz. Bu başlığı kullanan kod
// (ileride repository'ler, UI) SQLite'ın binlerce satırlık başlığını görmez;
// SQLite yalnızca .cpp dosyalarında, altyapının içinde kalır.
struct sqlite3;

namespace apppulse::infrastructure {

class SqliteDatabase {
public:
    // path: dosya yolu (UTF-8) ya da bellekte geçici veritabanı için ":memory:".
    // Dosya yoksa oluşturulur. Açılamazsa DatabaseError fırlatır.
    // Açılışta PRAGMA foreign_keys = ON çalıştırılır: SQLite'ta yabancı anahtar
    // denetimi BAĞLANTI başınadır ve varsayılan olarak KAPALIDIR. Şemadaki
    // PRAGMA satırı yalnızca şemayı yükleyen bağlantıyı etkilerdi.
    explicit SqliteDatabase(const std::string& path);

    // Yıkıcı: bağlantıyı kapatır. noexcept (C++'ta yıkıcılar varsayılan olarak
    // böyledir): Yıkıcıdan istisna fırlatmak programı sonlandırır.
    ~SqliteDatabase();

    // KOPYALAMA YASAK: İki nesne aynı bağlantıyı tutsaydı, ikisi de yıkılırken
    // bağlantıyı kapatmaya çalışırdı ("çifte serbest bırakma" hatası).
    SqliteDatabase(const SqliteDatabase&) = delete;
    SqliteDatabase& operator=(const SqliteDatabase&) = delete;

    // TAŞIMA SERBEST: Sahiplik başka nesneye devredilebilir; eski nesne boşalır.
    // noexcept önemli: std::vector gibi kaplar, taşıma noexcept değilse
    // güvenlik için kopyalamaya çalışır (bizde kopya yasak olduğu için derlenmezdi).
    SqliteDatabase(SqliteDatabase&& other) noexcept;
    SqliteDatabase& operator=(SqliteDatabase&& other) noexcept;

    // Sonuç döndürmeyen SQL'i çalıştırır (CREATE TABLE, PRAGMA, şema dosyası...).
    // Noktalı virgülle ayrılmış birden fazla ifade içerebilir.
    // DİKKAT: Kullanıcıdan gelen değerleri bu fonksiyona metin olarak EKLEMEYİN
    // (SQL enjeksiyonu riski). Değerli sorgular için SqliteStatement + bind kullanın.
    void execute(const std::string& sql);

    // Son INSERT'in oluşturduğu satırın id'si. Repository, kaydettiği nesneye
    // setId() ile bunu atayacak.
    std::int64_t lastInsertRowId() const;

    // Son INSERT/UPDATE/DELETE'in etkilediği satır sayısı.
    int changes() const;

    // SqliteStatement'ın ham bağlantıya erişmesi için. Sahiplik VERMEZ:
    // döndürülen işaretçi kapatılmamalı, saklanmamalı.
    sqlite3* handle() const noexcept { return db_; }

private:
    void close() noexcept;
    void requireOpen() const;   // taşınmış (boş) nesne kullanılırsa anlamlı hata

    sqlite3* db_ = nullptr;     // Sahip olduğumuz bağlantı; boşsa nullptr.
};

} // namespace apppulse::infrastructure
