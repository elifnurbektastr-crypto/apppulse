#pragma once
// -----------------------------------------------------------------------------
// AnnualVolume - dönemin kaybını yıla çevirirken kullanılan iş hacmi (Tampon 14, S4)
// -----------------------------------------------------------------------------
// Sorun (docs/DOGRULAMA.md, S4): Eski kural "yıllık = dönem × 365 / gün" idi; yani "her ay bu
// ay kadar yoğun" varsayımı. Yoğun bir ay (S4: Kasım'da günde 20, diğer aylar 10 iş) yılı
// %87 şişiriyordu.
//
// Onaylı kural (5 karar):
//   1. yıllık kayıp = dönem kaybı × (yıllık beklenen deneme sayısı ÷ dönemdeki deneme sayısı)
//      = "iş başına kayıp × yılda kaç iş". Hacim sabitse sonuç eskisiyle aynıdır.
//      Birim MODÜL: modüldeki tüm iş türleri birlikte sayılır (bir sorun birden çok iş türünde
//      görülebilir). Alternatif: iş türü bazında (daha doğru, daha karmaşık).
//   2. Yıllık hacim, ilk bulunan kaynaktan:
//        a) elle girilen yıllık iş sayısı (modül başına, ERP raporlarından),
//        b) dönem sonundan geriye en az 365 günlük geçmiş varsa: son 365 gündeki denemeler,
//        c) yoksa: eldeki tüm geçmişin günlük ortalaması × 365.
//   4. (c) kullanıldıysa ve dönemin günlük hacmi, dönem DIŞINDAKİ geçmişin günlük
//      ortalamasından %25'ten fazla farklıysa "bu dönem tipik olmayabilir" uyarısı.
//
// Sınır: Yoğun ayda iş başına kayıp da artıyorsa (acele -> daha çok hata) hacim düzeltmesi
// bunu göremez; iş başına kaybın dönemden yıla aynı kaldığı varsayılır.

#include "domain/DateTime.h"
#include "domain/IStructureRepository.h"
#include "domain/TaskAttempt.h"

#include <optional>
#include <vector>

namespace apppulse::application {

inline constexpr double kDaysPerYear = 365.0;
// Karar 4: dönemin günlük hacmi geçmişin 1,25 katından fazla ya da 0,75 katından az ise uyarı.
inline constexpr double kSeasonalityTolerance = 0.25;

enum class VolumeSource {
    Manual,            // a) elle girilen
    FullYearHistory,   // b) son 365 gün
    PartialHistory,    // c) bir yıldan kısa geçmiş, ortalama × 365
    PeriodOnly         // dönemde hiç deneme yok: eski kural (× 365 / gün), kayıp da zaten 0
};

// Hacim nasıl hesaplansın? (AnalyticsService'e dışarıdan verilir.)
struct AnnualizationInput {
    std::optional<double> manualAnnualAttempts;      // a) boş ya da <= 0 ise yok sayılır
    // Geçmiş hangi tarihe kadar sayılsın? Boşsa dönemin sonu. Önce/sonra karşılaştırması iki
    // pencere için AYNI tarihi verir; böylece ikisi aynı yıllık hacimle çevrilir.
    std::optional<domain::DateTime> historyEnd;
};

struct AnnualVolume {
    VolumeSource source = VolumeSource::PeriodOnly;
    double annualAttempts = 0.0;      // yıllık beklenen deneme sayısı
    int periodAttempts = 0;           // dönemde başlayan denemeler
    double periodDays = 0.0;
    double historyDays = 0.0;         // b/c: hacmin dayandığı gün sayısı (a'da 0)
    // c: dönemin günlük hacmi ÷ dönem dışındaki geçmişin günlük hacmi (dönem dışı veri yoksa boş).
    std::optional<double> intensityRatio;
    bool seasonalityWarning = false;  // karar 4

    // Dönem toplamını yıla çeviren çarpan.
    double factor() const;
};

// all: modülün TÜM denemeleri (dönem dışı dahil). Dönem: [periodStart, periodEnd).
AnnualVolume estimateAnnualVolume(const std::vector<domain::TaskAttempt>& all,
                                  const domain::DateTime& periodStart, const domain::DateTime& periodEnd,
                                  const AnnualizationInput& input = {});

// Tampon 14b: Panelden modülün yıllık işlem sayısını girme/silme (iş işlemi; updateInvestmentCost
// ile aynı gerekçe: UI'da olsaydı Qt olmadan test edilemezdi). Boş = bilinmiyor.
// Modül bulunamazsa ya da sayı pozitif değilse DomainError.
void updateModuleAnnualVolume(domain::IStructureRepository& structure, std::int64_t moduleId,
                              std::optional<double> annualAttempts);

} // namespace apppulse::application
