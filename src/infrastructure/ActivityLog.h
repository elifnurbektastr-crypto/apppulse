#pragma once
// -----------------------------------------------------------------------------
// ActivityLog - ajanın olay günlüğü ve denemelere dönüştürme (Tampon 18b)
// -----------------------------------------------------------------------------
// Ajan (18c) çalışanın bilgisayarında olayları yazar. Ham pencere başlığı YOKTUR (kurallarla
// ekran adına çevrilmiştir, ActivityRules) ve kişi adı YOKTUR (yalnızca rastgele anonim kod).
//
// olaylar.csv:  zaman;kod;olay;modul;is_turu;ad
//   03.11.2026 09:15:00;A7K2Q9;EKRAN;Depo;mal_kabul;      hedef sistemin ekranı öne geldi
//   03.11.2026 09:20:00;A7K2Q9;HATA;;;Barkod okuma hatası  hata penceresi (ad boşsa sorunu belirsiz)
//   03.11.2026 09:22:00;A7K2Q9;KACIS;;;Excel              kaçış aracına geçildi
//   03.11.2026 09:41:00;A7K2Q9;BOSTA;;;                   kullanıcı en az 2 dk dokunmadı (zaman = son dokunuş)
//   03.11.2026 09:50:00;A7K2Q9;AKTIF;;;                   kullanıcı geri döndü
//   03.11.2026 09:55:00;A7K2Q9;DIGER;;;                   kurala uymayan bir pencere / ajan durdu
//
// Dönüştürme kuralları (onaylı karar 3; sabitler aşağıda, ayarlanabilir):
//   - Bir ekranda geçen süre bir İŞ DENEMESİdir. Başka bir EKRAN'a geçmek işi o an bitirir.
//   - Ekrandan ayrılıp (DIGER) 5 dakikadan uzun dönülmezse iş AYRILDIĞI ANDA biter; 5 dakika
//     içinde aynı ekrana dönülürse iş sürer ama aradaki süre sayılmaz.
//   - Boşta geçen süre (BOSTA -> AKTIF) düşülür.
//   - İş sırasında kaçış aracına geçilirse (KACIS) oradaki süre KAÇIŞ dakikası olarak eklenir.
//     Aynı ekrana dönülürse iş sürer (sistemde biter); dönülmezse iş BAŞKA YOLDA bitmiş sayılır.
//     Kaçış aracında 60 dakikadan uzun kalınırsa bu işle ilgisiz sayılır: iş kaçışa geçtiği anda biter.
//   - Süre: başlangıç + (etkin ekran süresi + kaçış süresi). Bitiş saati bu yüzden hesaplanmış bir
//     değerdir: düşülen boşta/uzakta süreler çıkarılmıştır.
//   - Hata pencereleri işin sorunlarıdır; aynı sorunun her penceresi bir tekrar sayılır.
//   - 30 saniyeden kısa işler gürültüdür (pencereler arasında hızlı geçiş) ve atılır.
//   - Terk edilen işi ayırt edemez (her iş bitmiş sayılır); bu bir sınırdır.

#include "infrastructure/CsvImport.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace apppulse::infrastructure {

inline constexpr double kIdleThresholdMinutes = 2.0;     // ajan: bu kadar dokunulmazsa BOSTA yazar
inline constexpr double kAwayEndsAttemptMinutes = 5.0;   // ekrandan bu kadar uzak kalınırsa iş biter
inline constexpr double kEscapeMaxMinutes = 60.0;        // daha uzun kaçış bu işle ilgisiz sayılır
inline constexpr double kMinimumAttemptSeconds = 30.0;   // daha kısa iş gürültüdür

enum class ActivityKind { Screen, Error, Escape, Idle, Active, Other };

struct ActivityEvent {
    int line = 0;
    domain::DateTime at = domain::DateTime(2000, 1, 1);
    std::string userCode;   // anonim kod (kişi adı DEĞİL)
    ActivityKind kind = ActivityKind::Other;
    std::string module;     // EKRAN
    std::string taskType;   // EKRAN
    std::string name;       // HATA: sorun adı (boş = belirsiz); KACIS: araç adı
};

struct ActivityLog {
    std::vector<ActivityEvent> events;
    std::vector<ImportError> errors;   // dosya: "olaylar.csv"
    bool ok() const { return errors.empty(); }
};

inline constexpr std::string_view kActivityLogFileName = "olaylar.csv";

ActivityLog parseActivityLog(std::string_view csv);

// Olayları denemelere çevirir (her kod ayrı zaman çizelgesi, olaylar zamana göre sıralanır).
// Sonuç, CSV içe aktarmanın kullandığı ImportData'dır: importIntoDatabase ile yazılır.
// sorunlar alanı boştur (sorun bilgileri isteğe bağlı sorunlar.csv'den gelir).
ImportData convertActivityLog(const std::vector<ActivityEvent>& events);

// Tampon 18d: Ajanların ortak klasörü (karar A): klasördeki her .csv bir kişinin günlüğüdür
// (<kod>.csv); "sorunlar.csv" isteğe bağlı sorun listesi, "kurallar.csv" ajanın kuralıdır (atlanır).
// Hepsi okunur, olaylar birleştirilip dönüştürülür. Hata mesajlarında gerçek dosya adı ve satır var.
// Tek hata bile varsa çağıran hiçbir şey eklememeli (ya hepsi ya hiçbiri).
ImportData readActivityFolder(const std::filesystem::path& folder);

} // namespace apppulse::infrastructure
