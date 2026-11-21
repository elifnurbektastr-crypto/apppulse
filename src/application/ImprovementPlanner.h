#pragma once
// -----------------------------------------------------------------------------
// ImprovementPlanner - kayıp raporu + sorun listesi -> sıralı iyileştirme planı
// -----------------------------------------------------------------------------
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 6):
//   1. Sınıflandırılmamış kayıp plana girmez (düzeltilecek belirli sorunu yok);
//      ayrı bir rakam olarak taşınır: "önce sınıflandırılması gereken kayıp".
//   2. Çözülmüş (COZULDU) sorunlar plana girmez. ACIK ve INCELENIYOR girer.
//   3. Puanı ≤ 0 olanlar listede KALIR, alta düşer, "önerilmez" işaretlenir.
//   4. Dönemde kaybı ölçülmemiş açık sorunlar da listede (kayıp 0).
//   5. Çözüm maliyeti 0 olan satırlar "maliyet girilmemiş olabilir" diye işaretlenir.
//   6. Sıralama: puan (büyükten), eşitse yıllık kayıp (büyükten), eşitse
//      sorun numarası (küçükten). Sıra her çalıştırmada aynı olur.
//
// Veritabanına bağlı DEĞİL: Raporu ve sorunları parametre olarak alır; böylece
// tamamen bellekte test edilir. Kim çağırırsa (ileride panel) veriyi o getirir.
//
// İş birimi 2: Her satır kök nedene göre önerilen aksiyonu taşır (RootCauseAdvisor).

#include "application/IPrioritizationStrategy.h"
#include "application/ModuleLossReport.h"
#include "application/RootCauseAdvisor.h"
#include "domain/Issue.h"

#include <cstdint>
#include <string>
#include <vector>

namespace apppulse::application {

struct ImprovementRecommendation {
    std::int64_t issueId = 0;
    std::string title;
    domain::RootCause rootCause = domain::RootCause::TeknikHata;
    domain::IssueStatus status = domain::IssueStatus::Acik;

    double annualizedWeightedLossTl = 0.0;   // yıllık güven ağırlıklı kayıp
    double remediableRatio = 0.0;            // beklenen giderilebilir oran
    double expectedAnnualSavingsTl = 0.0;    // kayıp × oran
    double solutionCostTl = 0.0;             // tek seferlik
    double score = 0.0;                      // stratejinin puanı (NetBenefit: ilk yıl net fayda)

    bool recommended = false;                // puan > 0
    bool solutionCostMissing = false;        // maliyet 0: girilmemiş olabilir (uyarı)

    // İş birimi 2: Kök nedene göre NE yapılmalı, KİM yapmalı (sıralamayı etkilemez).
    RecommendedAction action;
};

struct ImprovementPlan {
    std::vector<ImprovementRecommendation> items;    // öncelik sırasında (ilk = en öncelikli)
    double unclassifiedAnnualizedLossTl = 0.0;       // plana girmeyen, sorunu belirsiz kayıp
};

class ImprovementPlanner {
public:
    // Stratejiye sahip değil (referans); strateji planlayıcıdan uzun yaşamalı.
    explicit ImprovementPlanner(const IPrioritizationStrategy& strategy);

    // issues: Raporun modülüne ait sorunlar (kayıtlı olmalı: id dolu).
    // Başka modülün sorunu ya da id'siz sorun verilirse DomainError.
    ImprovementPlan plan(const ModuleLossReport& report, const std::vector<domain::Issue>& issues) const;

private:
    const IPrioritizationStrategy& strategy_;
};

} // namespace apppulse::application
