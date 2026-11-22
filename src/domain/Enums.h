#pragma once
// -----------------------------------------------------------------------------
// Enums - domain'in sabit sözlüğü
// -----------------------------------------------------------------------------
// Bu enum'lar data/schema.sql içindeki CHECK (... IN (...)) listelerinin C++
// karşılığıdır. Veritabanındaki metin kodları ("SISTEMDE_TAMAMLANDI") yalnızca
// bu dosyanın .cpp'sinde yazılıdır; SQLite ve CSV okuyucuları da buradan çevirir.
//
// Neden "enum class", düz "enum" değil?
//   1. Kapsamlıdır: TaskOutcome::Terk ile FrictionKind::Terk çakışmaz.
//      (Düz enum'da ikisi de sadece "Terk" olur ve derleme hatası verir.)
//   2. Sessizce int'e dönüşmez: "if (outcome == 2)" gibi anlamsız karşılaştırmalar
//      derleme hatası olur.
//
// Neden değerler BÜYÜK_HARF değil de PascalCase (SistemdeTamamlandi)?
//   C++'ta BÜYÜK_HARF geleneksel olarak #define makroları içindir. Windows
//   başlıklarında ERROR, DELETE gibi makrolar var; enum değerlerimiz bunlarla
//   çakışabilirdi. Veritabanındaki BÜYÜK_HARF metin ayrıca toString ile üretilir.
//
// Neden tek dosya? Altı enum da küçük ve hep birlikte kullanılıyor. Büyürlerse ayrılır.
//
// Neden parse fonksiyonlarının adları farklı (parseTaskOutcome, parseDataSource...)?
//   C++'ta yalnızca dönüş tipi farklı olan fonksiyonlar aşırı yüklenemez
//   (overload). toString'de parametre tipi farklı olduğu için tek isim yeter;
//   parse'ta parametre hep string, bu yüzden isimler ayrı.

#include <array>
#include <string_view>

namespace apppulse::domain {

// Bir iş denemesinin nasıl bittiği. (Karar 1: ResolutionEvent ayrı sınıf değil,
// sonuç burada durur.)
enum class TaskOutcome {
    SistemdeTamamlandi,      // İş yazılımın içinde bitirildi.
    BaskaYoldaTamamlandi,    // İş başka araçta (Excel vb.) bitirildi -> kaçış.
    Terk                     // İş bitirilmedi.
};

// Verinin nereden geldiği; güven katsayısını belirler (Bölüm 7.8).
enum class DataSource {
    Otomatik,            // Sistem/simülatör kaydı (zaman damgası ölçümü).
    CalisanBildirimi,    // "Bu işi başka yolla mı yaptın?" sorusuna verilen cevap.
    YoneticiTahmini,     // Yöneticinin elle girdiği tahmin.
    Dogrulanmis,         // Teyit edilmiş veri.
    // Tampon 8: Sistemin işaretlerden ÇIKARDIĞI, çalışana henüz sorulmamış kaçış
    // (hata + terk ya da çok uzun süre). En düşük güvenle hesaba girer; çalışan
    // "evet" derse CalisanBildirimi'ne dönüşür, "hayır" derse silinir.
    // Neden ayrı bir kaynak? Mevcut ağırlık, senaryo (±delta) ve panel düzeneği
    // kendiliğinden çalışır; "tahmin" ya da "bildirim" diye yanlış etiketlenmez.
    SupheliKacis
};

// Tüm veri kaynakları; "her kaynak için ..." döngüleri için (örn. güven
// katsayılarını kaydetmek, panelde listelemek). C++'ta enum'un değerlerini
// otomatik dolaşmanın standart yolu yok; listeyi elle tutuyoruz ve
// EnumsTest bu listenin eksiksiz olduğunu denetliyor.
// "inline constexpr": Başlıkta tanımlı sabit; her .cpp aynı tek nesneyi görür.
inline constexpr std::array<DataSource, 5> kAllDataSources = {
    DataSource::Otomatik, DataSource::CalisanBildirimi,
    DataSource::YoneticiTahmini, DataSource::Dogrulanmis, DataSource::SupheliKacis};

// Kullanım olayının alt türü (usage_event.event_type sütunu).
// Her UsageEvent alt sınıfı kendi türünü type() ile bildirir; repository
// veritabanına yazarken bunu kullanır.
enum class EventType {
    Friction,     // Sürtünme: hata, yavaşlık, tekrar, terk
    Workaround    // Kaçış: çalışanın başka araca geçmesi
};

// Sürtünme (friction) olayının türü.
enum class FrictionKind {
    Hata,
    Yavaslik,
    Tekrar,
    Terk
};

// Beklenen sürenin nasıl belirlendiği (IBaselineCalculator stratejisi).
enum class BaselineMethod {
    Manuel,    // Yönetici girer.
    Medyan     // Hatasız, sistemde tamamlanan denemelerin medyanı.
};

// Sorunun kök nedeni; önerilen aksiyon buna göre değişir (Bölüm 7.7).
enum class RootCause {
    TeknikHata,
    KullanimZorlugu,
    EgitimEksigi,
    SurecUyumsuzlugu
};

// Tüm kök nedenler (kAllDataSources ile aynı gerekçe; EnumsTest eksiksizliği denetler).
inline constexpr std::array<RootCause, 4> kAllRootCauses = {
    RootCause::TeknikHata, RootCause::KullanimZorlugu,
    RootCause::EgitimEksigi, RootCause::SurecUyumsuzlugu};

// Bir sorunun (Issue) iş akışındaki durumu.
enum class IssueStatus {
    Acik,
    Inceleniyor,
    Cozuldu
};

// Tampon 8: Çalışanın "Bu işi başka yolla mı yaptın?" sorusuna cevabı (escape_check.answer).
enum class EscapeAnswer {
    Evet,    // başka araçla yaptı -> kaçış teyit edildi
    Hayir    // sistemde kaldı / bıraktı -> şüphe düştü
};

// --- Enum -> veritabanı metni ----------------------------------------------------
// string_view döndürmek güvenli: gösterdiği metinler programın ömrü boyunca
// yaşayan sabit literallerdir (kopya üretmez, bellek ayırmaz).
std::string_view toString(TaskOutcome value);
std::string_view toString(DataSource value);
std::string_view toString(EventType value);
std::string_view toString(FrictionKind value);
std::string_view toString(BaselineMethod value);
std::string_view toString(RootCause value);
std::string_view toString(IssueStatus value);
std::string_view toString(EscapeAnswer value);

// --- Veritabanı metni -> enum ----------------------------------------------------
// Tanımsız metin gelirse DomainError fırlatır. Büyük/küçük harf duyarlıdır:
// "terk" geçersizdir, "TERK" geçerlidir (şemadaki CHECK kısıtı gibi).
TaskOutcome    parseTaskOutcome(std::string_view text);
DataSource     parseDataSource(std::string_view text);
EventType      parseEventType(std::string_view text);
FrictionKind   parseFrictionKind(std::string_view text);
BaselineMethod parseBaselineMethod(std::string_view text);
RootCause      parseRootCause(std::string_view text);
IssueStatus    parseIssueStatus(std::string_view text);
EscapeAnswer   parseEscapeAnswer(std::string_view text);

} // namespace apppulse::domain
