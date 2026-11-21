#pragma once
// -----------------------------------------------------------------------------
// ImpactReportService - uygulanan iyileştirmelerin önce/sonra etkisi (Bölüm 7.8)
// -----------------------------------------------------------------------------
// "Tahmini tasarruf ≠ gerçekleşen tasarruf." Her iyileştirme için (uygulama tarihi T):
//
//   önce  = [T − 30 gün, T)    sorunun yıllık güven ağırlıklı kaybı
//   sonra = [T, T + 30 gün)    aynı sorunun yıllık güven ağırlıklı kaybı
//   gerçekleşen yıllık tasarruf = önce − sonra
//   tahmini yıllık tasarruf     = önce × giderilebilir oran
//   gerçekleşme oranı           = gerçekleşen / tahmini
//
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 11):
//   - Pencereler EŞİT uzunlukta (varsayılan 30 gün); veri yetmiyorsa veri sınırında
//     kesilir. Kayıplar yıllıklandırıldığı için farklı uzunluklar da TL/yıl'da karşılaştırılır.
//   - Yetersiz veri: Pencerelerden birinde 14 günden az veri ya da 20'den az deneme
//     varsa oran GÖSTERİLMEZ ("yetersiz veri"); rakamlar yine raporlanır.
//   - Deneme sayısı modül düzeyindedir (verinin hacmine dair kaba bir gösterge).
//   - YORUM SINIRI: Önce/sonra farkı KORELASYONDUR, kesin neden değildir; aynı
//     dönemde başka değişiklikler de (yeni personel, iş hacmi) etkili olabilir.
//
// Sınıf diyagramındaki ImpactReportService. Kendisi hesap yapmaz; her pencere için
// AnalyticsService'i çağırır (aynı kayıp/dağıtma/TL kuralları).

#include "application/AnalyticsService.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"
#include "domain/IInterventionRepository.h"
#include "domain/IIssueRepository.h"
#include "domain/ITaskAttemptRepository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

struct InterventionImpact {
    std::int64_t interventionId = 0;
    std::int64_t issueId = 0;
    std::int64_t moduleId = 0;
    std::string issueTitle;
    domain::DateTime appliedAt = domain::DateTime(2000, 1, 1);
    std::optional<std::string> note;

    double beforeDays = 0.0;                 // gerçekte kullanılan pencere uzunlukları
    double afterDays = 0.0;
    int beforeAttempts = 0;                  // modülün penceredeki deneme sayısı
    int afterAttempts = 0;

    double beforeAnnualLossTl = 0.0;         // yıllık güven ağırlıklı kayıp
    double afterAnnualLossTl = 0.0;
    double realizedAnnualSavingsTl = 0.0;    // önce − sonra (negatif olabilir: kötüleşme)
    double estimatedAnnualSavingsTl = 0.0;   // önce × giderilebilir oran

    bool sufficientData = false;
    std::optional<double> realizationRate;   // yetersiz veri ya da tahmin 0 ise boş
};

class ImpactReportService {
public:
    static constexpr double kDefaultWindowDays = 30.0;
    static constexpr double kDefaultMinimumDays = 14.0;
    static constexpr int kDefaultMinimumAttempts = 20;

    // Bağımlılıklara sahip değil (referans). Eşikler testler için ayarlanabilir.
    ImpactReportService(const AnalyticsService& analytics,
                        const domain::ITaskAttemptRepository& attempts,
                        const domain::IIssueRepository& issues,
                        const domain::IInterventionRepository& interventions,
                        double windowDays = kDefaultWindowDays,
                        double minimumDays = kDefaultMinimumDays,
                        int minimumAttempts = kDefaultMinimumAttempts);

    // Bu modüllerdeki, dataEnd'den önce uygulanmış tüm iyileştirmelerin etkisi (tarih sırasıyla).
    // dataEnd: Elde veri bulunan son an (hariç); "sonra" penceresi burada kesilir.
    std::vector<InterventionImpact> analyze(const std::vector<std::int64_t>& moduleIds,
                                            const domain::DateTime& dataEnd,
                                            const domain::Assumptions& assumptions) const;

private:
    const AnalyticsService& analytics_;
    const domain::ITaskAttemptRepository& attempts_;
    const domain::IIssueRepository& issues_;
    const domain::IInterventionRepository& interventions_;
    double windowDays_;
    double minimumDays_;
    int minimumAttempts_;
};

} // namespace apppulse::application
