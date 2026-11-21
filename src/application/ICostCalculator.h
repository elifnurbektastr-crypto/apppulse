#pragma once
// -----------------------------------------------------------------------------
// ICostCalculator - kayıp dakikayı TL'ye çeviren STRATEJİ arayüzü
// -----------------------------------------------------------------------------
// Sınıf diyagramındaki ICostCalculator (onaylanan karar 5).
// Şimdilik tek uygulaması var: TimeBasedCostCalculator (süre × saatlik maliyet).
// Neden yine de arayüz? Maliyet yöntemi değişebilir: örn. "saatlik maliyet +
// genel gider payı" ya da "iş türüne göre farklı maliyet". AnalyticsService
// yalnızca bu arayüzü bilir; yeni yöntem eklemek servisi değiştirmez.

#include "domain/Assumptions.h"
#include "domain/Enums.h"

namespace apppulse::application {

class ICostCalculator {
public:
    virtual ~ICostCalculator() = default;

    // Ağırlıksız maliyet (TL): Veri kaynağının güvenilirliği hesaba katılmaz.
    virtual double costTl(double minutes, const domain::Assumptions& assumptions) const = 0;

    // Güven ağırlıklı maliyet (TL): Bölüm 7.4. Raporlardaki ana rakam budur.
    virtual double weightedCostTl(double minutes, domain::DataSource source,
                                  const domain::Assumptions& assumptions) const = 0;
};

} // namespace apppulse::application
