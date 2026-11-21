#pragma once
// -----------------------------------------------------------------------------
// NetBenefitStrategy - öncelik puanı = İLK YIL net faydası (Bölüm 7.5)
// -----------------------------------------------------------------------------
//   beklenen yıllık tasarruf = yıllık ağırlıklı kayıp × giderilebilir oran
//   net fayda                = beklenen yıllık tasarruf − çözüm maliyeti
//
// Örnek: Yıllık kayıp 50.000 TL, oran 0,7, çözüm 5.000 TL
//   tasarruf = 35.000 TL, net fayda = 30.000 TL
//
// "İlk yıl" çünkü bir yıllık tasarruf, TEK SEFERLİK çözüm maliyetiyle
// karşılaştırılıyor. Çok yıllı bakış geri ödeme süresiyle gelecek (İş birimi 4).

#include "application/IPrioritizationStrategy.h"

namespace apppulse::application {

class NetBenefitStrategy final : public IPrioritizationStrategy {
public:
    double score(const domain::Issue& issue, double annualizedWeightedLossTl) const override;
};

// Planlayıcı da tasarrufu ayrıca gösterdiği için formülün bu parçası ortak.
double expectedAnnualSavingsTl(const domain::Issue& issue, double annualizedWeightedLossTl);

} // namespace apppulse::application
