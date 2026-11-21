#pragma once
// -----------------------------------------------------------------------------
// SqliteStatement - hazırlanmış SQL sorgusunun (prepared statement) RAII sarmalayıcısı
// -----------------------------------------------------------------------------
// Kullanım:
//     SqliteStatement insert(db, "INSERT INTO issue (module_id, title) VALUES (?, ?)");
//     insert.bind(1, moduleId);          // ? yer tutucularına değer bağla (1'den başlar)
//     insert.bind(2, title);
//     insert.step();                     // çalıştır
//
//     SqliteStatement select(db, "SELECT id, title FROM issue");
//     while (select.step()) {            // her satır için true
//         auto id = select.getInt64(0);  // sütunlar 0'dan başlar
//         auto title = select.getText(1);
//     }
//
// DİKKAT: bind indeksleri 1'den, sütun (get) indeksleri 0'dan başlar. Bu
// SQLite'ın kendi kuralı; sarmalayıcıda değiştirmedik ki SQLite belgeleriyle
// tutarlı kalsın.
//
// NEDEN "?" + bind, NEDEN METNE EKLEMEK DEĞİL? (SQL enjeksiyonu)
//   "... WHERE title = '" + baslik + "'" yazsaydık, başlığı  x'; DROP TABLE issue; --
//   olan bir kayıt tabloyu silebilirdi. bind ile verilen değer HER ZAMAN veri
//   olarak işlenir, asla SQL kodu olarak değil. Bir test bunu kanıtlıyor.
//
// RAII - Rule of Zero:
//   Sorgu nesnesi std::unique_ptr<sqlite3_stmt, StatementDeleter> içinde.
//   unique_ptr'a "bu işaretçiyi delete ile değil sqlite3_finalize ile serbest
//   bırak" diyoruz (özel silici). Sonuç: Yıkıcı, kopya ve taşıma işlemlerinin
//   HİÇBİRİNİ yazmıyoruz; unique_ptr hepsini doğru yapıyor:
//     - kopyalama otomatik yasak, taşıma otomatik serbest,
//     - kurucu yarıda istisna fırlatsa bile unique_ptr üyesi temizlenir.
//   SqliteDatabase'deki elle yazılmış Rule of Five ile karşılaştırın:
//   aynı güvenlik, çok daha az (ve hata yapılamayacak kadar az) kod.
//
// ÖMÜR: Sorgu, ait olduğu SqliteDatabase'den daha uzun yaşamamalı. (Yaşarsa
// çökme olmaz, sqlite3_close_v2 sayesinde bağlantı son sorgu bitene kadar
// bekler; ama tasarım olarak sorgular kısa ömürlüdür: oluştur, çalıştır, bitir.)

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

struct sqlite3;
struct sqlite3_stmt;

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteStatement {
public:
    // SQL'i derler (hazırlar). Hatalı SQL'de DatabaseError fırlatır.
    // Tek bir ifade kabul edilir; "SELECT 1; DROP ..." gibi ikinci ifade reddedilir.
    SqliteStatement(SqliteDatabase& database, std::string_view sql);

    // --- Değer bağlama (indeks 1'den başlar) ---------------------------------------
    // Neden ayrıca int sürümü? bind(1, 5) yazınca 5 (int) hem int64'e hem double'a
    // eşit "maliyetle" dönüşebilir; derleyici hangisini seçeceğini bilemez
    // ("ambiguous" hatası). int sürümü bu belirsizliği kaldırır.
    void bind(int index, int value);
    void bind(int index, std::int64_t value);
    void bind(int index, double value);
    void bind(int index, std::string_view value);   // std::string ve "metin" de buraya gelir
    void bindNull(int index);

    // Boş olabilen değerler (domain'deki std::optional alanlar) için:
    // doluysa değeri, boşsa NULL bağlar. Şablon olduğu için tanımı başlıkta.
    template <typename T>
    void bind(int index, const std::optional<T>& value)
    {
        if (value.has_value()) {
            bind(index, *value);
        } else {
            bindNull(index);
        }
    }

    // --- Çalıştırma ------------------------------------------------------------------
    // Bir adım çalıştırır. true: okunacak bir satır var. false: sorgu bitti.
    // Hata (örn. UNIQUE ihlali) olursa DatabaseError fırlatır.
    bool step();

    // Sorguyu başa sarar ve bağlı değerleri temizler; aynı hazırlanmış sorgu
    // yeni değerlerle tekrar kullanılabilir (çok sayıda INSERT için hızlıdır).
    void reset();

    // --- Sütun okuma (indeks 0'dan başlar; yalnızca step() true döndükten sonra) -
    // Zorunlu sütunlar: Değer NULL ise DatabaseError. Sessizce 0 ya da ""
    // döndürmüyoruz; eksik veri, sahte bir ölçüme dönüşmemeli.
    std::int64_t getInt64(int column) const;
    double getDouble(int column) const;
    std::string getText(int column) const;

    // Boş olabilen sütunlar: NULL ise boş optional.
    bool isNull(int column) const;
    std::optional<std::int64_t> getOptionalInt64(int column) const;
    std::optional<double> getOptionalDouble(int column) const;
    std::optional<std::string> getOptionalText(int column) const;

private:
    // unique_ptr'ın özel silicisi: Nesne yok olurken sqlite3_finalize çağırır.
    struct StatementDeleter {
        void operator()(sqlite3_stmt* statement) const noexcept;
    };

    void checkBind(int resultCode, int index) const;
    void requireColumn(int column) const;      // satır var mı, sütun geçerli mi?
    void requireNotNull(int column) const;

    sqlite3* db_;                                            // sahip DEĞİL (sadece hata mesajı için)
    std::unique_ptr<sqlite3_stmt, StatementDeleter> stmt_;   // sahip
    bool hasRow_ = false;                                    // step() en son satır mı döndürdü?
};

} // namespace apppulse::infrastructure
