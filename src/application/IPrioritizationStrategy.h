#pragma once
// -----------------------------------------------------------------------------
// IPrioritizationStrategy - "Hangi sorun önce düzeltilmeli?" sorusunun STRATEJİ arayüzü
// -----------------------------------------------------------------------------
// Sınıf diyagramındaki IPrioritizationStrategy. Şimdilik tek uygulaması var:
// NetBenefitStrategy (net fayda). Neden arayüz?
//   Önceliklendirme bir yönetim tercihidir; farklı kurumlar farklı ölçüt
//   isteyebilir: "en hızlı geri ödenen önce" (İş birimi 4), "en yüksek kayıp
//   önce", "kötümser senaryoya göre net fayda" (İş birimi 3)...
//   ImprovementPlanner sıralamayı yapar ama PUANIN nasıl hesaplandığını bilmez;
//   yeni ölçüt = yeni strateji sınıfı, planlayıcı değişmez.
//
// Puan kuralı: Büyük puan = daha öncelikli. Puan > 0 ise sorun "öneriliyor".

#include "domain/Issue.h"

namespace apppulse::application {

class IPrioritizationStrategy {
public:
    virtual ~IPrioritizationStrategy() = default;

    // annualizedWeightedLossTl: Bu sorunun yıllık güven ağırlıklı kaybı (TL).
    virtual double score(const domain::Issue& issue, double annualizedWeightedLossTl) const = 0;
};

} // namespace apppulse::application
