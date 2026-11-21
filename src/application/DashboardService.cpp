#include "application/DashboardService.h"

#include <algorithm>
#include <iterator>

namespace apppulse::application {

using namespace apppulse::domain;

DashboardService::DashboardService(const AnalyticsService& analytics, const ImprovementPlanner& planner,
                                   const IStructureRepository& structure, const IIssueRepository& issues)
    : analytics_(analytics)
    , planner_(planner)
    , structure_(structure)
    , issues_(issues)
{
}

std::vector<Module> DashboardService::modules(std::int64_t applicationId) const
{
    return structure_.findModulesByApplication(applicationId);
}

DashboardData DashboardService::build(std::int64_t applicationId, std::optional<std::int64_t> moduleId,
                                      const DateTime& periodStart, const DateTime& periodEnd,
                                      const Assumptions& assumptions) const
{
    DashboardData data;
    double rawTl = 0.0;
    double weightedTl = 0.0;
    double measuredMinutes = 0.0;
    double totalMinutes = 0.0;

    for (const Module& module : structure_.findModulesByApplication(applicationId)) {
        if (moduleId.has_value() && *module.id() != *moduleId) {
            continue;
        }
        const ModuleLossReport report =
            analytics_.analyzeModule(*module.id(), periodStart, periodEnd, assumptions);
        const ImprovementPlan plan = planner_.plan(report, issues_.findByModule(*module.id()));

        data.annualizedWeightedLossTl += report.total.annualizedWeightedCostTl;
        data.unclassifiedAnnualizedLossTl += plan.unclassifiedAnnualizedLossTl;
        rawTl += report.total.costTl;
        weightedTl += report.total.weightedCostTl;
        measuredMinutes += report.total.measuredMinutes;
        totalMinutes += report.total.totalMinutes();

        for (const ImprovementRecommendation& item : plan.items) {
            data.priorities.push_back({*module.id(), module.name(), item});
        }
    }

    data.periodLostHours = totalMinutes / 60.0;
    if (rawTl > 0.0) {
        data.weightedToRawRatio = weightedTl / rawTl;
    }
    if (totalMinutes > 0.0) {
        data.measuredShare = measuredMinutes / totalMinutes;
    }

    // Modüller arası öncelik: ImprovementPlanner ile aynı kural (puan ↓, kayıp ↓, sorun no ↑).
    std::sort(data.priorities.begin(), data.priorities.end(), [](const DashboardRow& a, const DashboardRow& b) {
        if (a.item.score != b.item.score) {
            return a.item.score > b.item.score;
        }
        if (a.item.annualizedWeightedLossTl != b.item.annualizedWeightedLossTl) {
            return a.item.annualizedWeightedLossTl > b.item.annualizedWeightedLossTl;
        }
        return a.item.issueId < b.item.issueId;
    });

    // En pahalı 3: yalnızca kaybı olanlar, yıllık kayba göre.
    // std::partial_sort: Yalnızca ilk N elemanı sıralar (tüm listeyi sıralamaktan ucuz).
    std::vector<DashboardRow> withLoss;
    std::copy_if(data.priorities.begin(), data.priorities.end(), std::back_inserter(withLoss),
                 [](const DashboardRow& row) { return row.item.annualizedWeightedLossTl > 0.0; });
    const std::size_t count = std::min(kMostExpensiveCount, withLoss.size());
    std::partial_sort(withLoss.begin(), withLoss.begin() + static_cast<std::ptrdiff_t>(count), withLoss.end(),
                      [](const DashboardRow& a, const DashboardRow& b) {
                          return a.item.annualizedWeightedLossTl > b.item.annualizedWeightedLossTl;
                      });
    withLoss.resize(count);
    data.mostExpensive = std::move(withLoss);

    // Kök nedene göre dağılım (İş birimi 2). Dört nedenin hepsi listelenir: Kaybı 0
    // olan nedeni göstermek de bilgidir ("bu dönem süreç kaynaklı kayıp yok").
    double classifiedTotal = 0.0;
    double nonTechnicalTotal = 0.0;
    for (RootCause cause : kAllRootCauses) {
        RootCauseLoss entry;
        entry.rootCause = cause;
        entry.action = recommendActionFor(cause);
        for (const DashboardRow& row : data.priorities) {
            if (row.item.rootCause == cause) {
                entry.annualizedWeightedLossTl += row.item.annualizedWeightedLossTl;
                ++entry.issueCount;
            }
        }
        classifiedTotal += entry.annualizedWeightedLossTl;
        if (!isTechnical(cause)) {
            nonTechnicalTotal += entry.annualizedWeightedLossTl;
        }
        data.lossByRootCause.push_back(entry);
    }
    if (classifiedTotal > 0.0) {
        for (RootCauseLoss& entry : data.lossByRootCause) {
            entry.share = entry.annualizedWeightedLossTl / classifiedTotal;
        }
        data.nonTechnicalShare = nonTechnicalTotal / classifiedTotal;
    }
    // stable_sort: Kaybı eşit nedenler (örn. ikisi de 0) yukarıdaki sabit sırada kalsın.
    std::stable_sort(data.lossByRootCause.begin(), data.lossByRootCause.end(),
                     [](const RootCauseLoss& a, const RootCauseLoss& b) {
                         return a.annualizedWeightedLossTl > b.annualizedWeightedLossTl;
                     });

    return data;
}

} // namespace apppulse::application
