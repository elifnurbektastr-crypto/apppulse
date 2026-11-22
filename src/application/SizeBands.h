#pragma once
// -----------------------------------------------------------------------------
// SizeBands - iş büyüklüğüne göre gruplanmış beklenen süre (Tampon 12, S1 düzeltmesi)
// -----------------------------------------------------------------------------
// Sorun (docs/DOGRULAMA.md, S1): Gizli zorluk hem hatayı hem süreyi artırınca hatasız
// (çoğu kolay) işlerin medyanı, hatalı (çoğu zor) işler için "beklenen süre" olur ve işin
// zorluğu da hataya yazılır: kayıp ≈ 2 kat çıkar. Zorluk veride yoksa hiçbir hesap bunu
// ayıramaz; ama ERP çoğunlukla zorluğun bir göstergesini verir: kalem sayısı.
//
// Kural (onaylı, docs/VARSAYIMLAR.md Bölüm 2):
//   - Bir iş türünün temiz denemeleri iş büyüklüğüne göre ÜÇ gruba bölünür (küçük / orta /
//     büyük). Sınırlar verinin kendi üçte birlik dilimleridir (temiz denemelerin büyüklükleri).
//   - Her denemenin beklenen süresi KENDİ grubunun medyanıdır: büyük iş büyük işlerle karşılaştırılır.
//   - Grupta 5'ten az temiz deneme varsa ya da denemenin büyüklüğü bilinmiyorsa, iş türünün
//     genel beklenen süresi (manuel ya da medyan) kullanılır: eski davranış.
//   - Neden "birim başına süre" (dk / kalem) değil? İşlerin çoğunda sabit bir açılış süresi
//     var; oran küçük işleri olduğundan yavaş gösterirdi. Gruplama bu varsayımı gerektirmez.
//   - Not: Büyüklük bilgisi olan denemelerde grup medyanı, manuel beklenen sürenin de önüne
//     geçer (veriye dayalı, daha ince). Demo verisinde büyüklük yok; demo rakamları değişmez.

#include "domain/Assumptions.h"
#include "domain/TaskAttempt.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

inline constexpr int kSizeBandCount = 3;
inline constexpr int kMinimumBandSample = 5;   // medyan beklenen süre eşiğiyle aynı

struct SizeBands {
    // Üst sınırlar (dahil): büyüklük <= lowerEdge -> küçük; <= upperEdge -> orta; üstü büyük.
    // Büyüklük bilgisi olan temiz deneme yoksa boş (gruplama yok).
    std::optional<int> lowerEdge;
    std::optional<int> upperEdge;
    std::array<std::optional<double>, kSizeBandCount> medians{};   // grupta yeterli örnek yoksa boş
    std::array<int, kSizeBandCount> sampleCounts{};

    bool active() const { return lowerEdge.has_value() && upperEdge.has_value(); }
    // Büyüklüğün grubu (0 küçük, 1 orta, 2 büyük); gruplama yoksa boş.
    std::optional<int> bandOf(int units) const;
};

// Modüldeki bir iş türünün temiz denemelerinden grupları kurar (temiz = beklenen süre tanımı).
SizeBands buildSizeBands(const std::vector<domain::TaskAttempt>& attempts, std::int64_t moduleId,
                         const std::string& taskType, const domain::Assumptions& assumptions);

// Bu denemenin beklenen süresi: büyüklüğü biliniyor ve grubunda yeterli örnek varsa grup medyanı,
// değilse iş türünün genel beklenen süresi (taskLevel; o da yoksa boş).
std::optional<double> expectedMinutesFor(const domain::TaskAttempt& attempt, std::optional<double> taskLevel,
                                         const SizeBands& bands);

} // namespace apppulse::application
