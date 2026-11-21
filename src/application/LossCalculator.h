#pragma once
// -----------------------------------------------------------------------------
// LossCalculator - bir denemenin kaybettirdiği süre (dakika) ve bu rakamın DAYANAĞI
// -----------------------------------------------------------------------------
// Kural (Bölüm 7.1-7.2, docs/VARSAYIMLAR.md Bölüm 3):
//
//   Aykırı mı (süre > 480 dk)?            -> 0,  dayanak: Outlier (hesaba katılmaz)
//   Beklenen süre VAR ve süre biliniyor:
//       süre > beklenen × yavaşlık eşiği  -> süre - beklenen,  dayanak: Measured
//       değilse                           -> 0,                dayanak: NotSlow
//   Aksi halde (baseline yok ya da süre bilinmiyor):
//       Σ olay.estimatedLostMinutes()     ->                   dayanak: Estimated
//
// Neden sadece sayı değil de "dayanak" da döndürüyoruz?
//   Bölüm 12: "Tahmin ile ölçümü karıştırma." Rapor, toplam kaybın ne kadarının
//   zaman damgası ÖLÇÜMÜNE, ne kadarının TAHMİNE dayandığını ayrı gösterecek.
//   Tek bir double döndürseydik bu bilgi kaybolurdu.
//
// Neden sınıf değil de serbest fonksiyon?
//   Saklanacak bir durum yok: Aynı girdi her zaman aynı sonucu verir (saf fonksiyon).
//   Beklenen süre DIŞARIDAN verilir; böylece medyan her deneme için yeniden
//   hesaplanmaz (AnalyticsService iş türü başına bir kez hesaplayıp verecek).

#include "domain/Assumptions.h"
#include "domain/TaskAttempt.h"

#include <optional>

namespace apppulse::application {

enum class LossBasis {
    Measured,    // Ölçüm: gerçek süre - beklenen süre
    NotSlow,     // Ölçüldü, eşiğin altında: kayıp yok
    Estimated,   // Yedek tahmin: olaylardan (baseline yok ya da süre bilinmiyor)
    Outlier      // Aykırı değer: hesaba katılmadı
};

struct AttemptLoss {
    double lostMinutes = 0.0;
    LossBasis basis = LossBasis::NotSlow;
};

// expectedMinutes: Bu denemenin iş türü için beklenen süre; bilinmiyorsa boş.
// Doluysa 0'dan büyük olmalı (değilse DomainError).
AttemptLoss calculateAttemptLoss(const domain::TaskAttempt& attempt,
                                 std::optional<double> expectedMinutes,
                                 const domain::Assumptions& assumptions);

} // namespace apppulse::application
