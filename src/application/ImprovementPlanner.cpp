#include "application/ImprovementPlanner.h"

#include "application/NetBenefitStrategy.h"
#include "domain/DomainError.h"

#include <algorithm>
#include <unordered_map>

namespace apppulse::application {

using namespace apppulse::domain;

ImprovementPlanner::ImprovementPlanner(const IPrioritizationStrategy& strategy)
    : strategy_(strategy)
{
}

ImprovementPlan ImprovementPlanner::plan(const ModuleLossReport& report,
                                         const std::vector<Issue>& issues) const
{
    ImprovementPlan result;
    result.unclassifiedAnnualizedLossTl = report.unclassified.annualizedWeightedCostTl;

    // Rapordaki sorun kayıpları: sorun id -> yıllık ağırlıklı TL (hızlı arama için).
    std::unordered_map<std::int64_t, double> annualLossByIssue;
    for (const IssueLoss& loss : report.issues) {
        annualLossByIssue[loss.issueId] = loss.totals.annualizedWeightedCostTl;
    }

    for (const Issue& issue : issues) {
        if (!issue.id().has_value()) {
            throw DomainError("Plana kaydedilmemiş (id'siz) sorun verilemez: " + issue.title());
        }
        if (issue.moduleId() != report.moduleId) {
            throw DomainError("Sorun raporun modülüne ait değil: " + issue.title());
        }
        if (issue.status() == IssueStatus::Cozuldu) {
            continue;   // karar 2: çözülmüş sorunlar plana girmez
        }

        // Dönemde kaybı ölçülmemiş sorun: kayıp 0 (karar 4).
        const auto found = annualLossByIssue.find(*issue.id());
        const double annualLoss = found != annualLossByIssue.end() ? found->second : 0.0;

        ImprovementRecommendation item;
        item.issueId = *issue.id();
        item.title = issue.title();
        item.rootCause = issue.rootCause();
        item.status = issue.status();
        item.annualizedWeightedLossTl = annualLoss;
        item.remediableRatio = issue.remediableRatio();
        item.expectedAnnualSavingsTl = expectedAnnualSavingsTl(issue, annualLoss);
        item.solutionCostTl = issue.solutionCost();
        item.score = strategy_.score(issue, annualLoss);   // sanal çağrı: hangi strateji olduğu bilinmiyor
        // "Önerilir" stratejiden BAĞIMSIZ: ilk yıl net fayda > 0. (Önceden "puan > 0"
        // idi; NetBenefitStrategy ile aynı sonucu verir, ama başka bir strateji,
        // örn. "en yüksek kayıp", her kayıplı sorunu önerilir gösterirdi.)
        item.recommended = item.expectedAnnualSavingsTl - item.solutionCostTl > 0.0;
        item.payback = calculatePayback(item.solutionCostTl, item.expectedAnnualSavingsTl);
        item.solutionCostMissing = issue.solutionCost() == 0.0;
        item.action = recommendActionFor(issue.rootCause());   // puana dokunmaz
        result.items.push_back(std::move(item));
    }

    // Karar 6: puan ↓, yıllık kayıp ↓, sorun no ↑. Üç ölçütlü karşılaştırma.
    // Neden std::stable_sort değil? Son ölçüt (id) benzersiz olduğu için iki
    // eleman asla "eşit" çıkmaz; std::sort da her seferinde aynı sırayı verir.
    std::sort(result.items.begin(), result.items.end(),
              [](const ImprovementRecommendation& a, const ImprovementRecommendation& b) {
                  if (a.score != b.score) {
                      return a.score > b.score;
                  }
                  if (a.annualizedWeightedLossTl != b.annualizedWeightedLossTl) {
                      return a.annualizedWeightedLossTl > b.annualizedWeightedLossTl;
                  }
                  return a.issueId < b.issueId;
              });
    return result;
}

} // namespace apppulse::application
