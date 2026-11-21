#pragma once
// -----------------------------------------------------------------------------
// TimeBasedCostCalculator - zamana dayalı maliyet
// -----------------------------------------------------------------------------
//   ağırlıksız TL = dakika / 60 × saatlik maliyet
//   ağırlıklı TL  = ağırlıksız TL × güven katsayısı(veri kaynağı)
//
// Örnek: 9 dk, saatlik 300 TL, kaynak CALISAN_BILDIRIMI (0,6)
//   ağırlıksız = 9/60 × 300 = 45 TL,  ağırlıklı = 45 × 0,6 = 27 TL

#include "application/ICostCalculator.h"

namespace apppulse::application {

class TimeBasedCostCalculator final : public ICostCalculator {
public:
    // dakika >= 0 olmalı (değilse DomainError).
    double costTl(double minutes, const domain::Assumptions& assumptions) const override;
    double weightedCostTl(double minutes, domain::DataSource source,
                          const domain::Assumptions& assumptions) const override;
};

} // namespace apppulse::application
