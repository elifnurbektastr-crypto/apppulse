#include "application/ScenarioAnalyzer.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <unordered_map>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

// Rapordaki sorun kayıpları: sorun id -> yıllık ağırlıklı TL.
std::unordered_map<std::int64_t, double> annualLossByIssue(const ModuleLossReport& report)
{
    std::unordered_map<std::int64_t, double> result;
    for (const IssueLoss& loss : report.issues) {
        result[loss.issueId] = loss.totals.annualizedWeightedCostTl;
    }
    return result;
}

double lookup(const std::unordered_map<std::int64_t, double>& map, std::int64_t key)
{
    const auto it = map.find(key);
    return it != map.end() ? it->second : 0.0;   // dönemde kaybı yoksa 0
}

} // namespace (anonim)

Assumptions assumptionsFor(Scenario scenario, const Assumptions& base)
{
    if (scenario == Scenario::Expected) {
        return base;
    }
    const double sign = scenario == Scenario::Pessimistic ? -1.0 : 1.0;
    Assumptions adjusted = base;   // kopya: diğer varsayımlar (saatlik maliyet vb.) aynı kalır
    for (DataSource source : kAllDataSources) {
        // std::clamp (C++17): değeri [0, 1] aralığına sıkıştırır.
        // Örn. doğrulanmış 1,0 + 0,1 -> 1,0 (1,1 olamaz).
        const double weight = base.confidenceWeight(source) + sign * base.confidenceDelta();
        adjusted.setConfidenceWeight(source, std::clamp(weight, 0.0, 1.0));
    }
    return adjusted;
}

double remediableRatioFor(Scenario scenario, const Issue& issue)
{
    switch (scenario) {
    case Scenario::Pessimistic: return issue.remediableRatioLow();
    case Scenario::Expected:    return issue.remediableRatio();
    case Scenario::Optimistic:  return issue.remediableRatioHigh();
    }
    throw DomainError("Bilinmeyen senaryo");
}

Robustness classifyRobustness(const ScenarioValues& net)
{
    if (net.pessimistic > 0.0) {
        return Robustness::Robust;
    }
    if (net.expected > 0.0) {
        return Robustness::AssumptionDependent;
    }
    if (net.optimistic > 0.0) {
        return Robustness::OptimisticOnly;
    }
    return Robustness::NotProfitable;
}

std::string robustnessLabel(Robustness robustness)
{
    switch (robustness) {
    case Robustness::Robust:              return "Sağlam";
    case Robustness::AssumptionDependent: return "Varsayıma bağlı";
    case Robustness::OptimisticOnly:      return "Yalnızca iyimser senaryoda kârlı";
    case Robustness::NotProfitable:       return "Kârlı değil";
    }
    return "?";
}

ScenarioAnalyzer::ScenarioAnalyzer(const AnalyticsService& analytics)
    : analytics_(analytics)
{
}

ModuleScenarios ScenarioAnalyzer::analyzeModule(const ModuleLossReport& expectedReport,
                                                const std::vector<Issue>& issues,
                                                const Assumptions& assumptions) const
{
    // Kötümser ve iyimser senaryolar: aynı modül ve dönem, katsayıları değişmiş varsayımlar.
    const ModuleLossReport pessimisticReport = analytics_.analyzeModule(
        expectedReport.moduleId, expectedReport.periodStart, expectedReport.periodEnd,
        assumptionsFor(Scenario::Pessimistic, assumptions), expectedReport.annualization);
    const ModuleLossReport optimisticReport = analytics_.analyzeModule(
        expectedReport.moduleId, expectedReport.periodStart, expectedReport.periodEnd,
        assumptionsFor(Scenario::Optimistic, assumptions), expectedReport.annualization);

    ModuleScenarios result;
    result.totalAnnualLossTl = {pessimisticReport.total.annualizedWeightedCostTl,
                                expectedReport.total.annualizedWeightedCostTl,
                                optimisticReport.total.annualizedWeightedCostTl};

    const auto pessimisticLoss = annualLossByIssue(pessimisticReport);
    const auto expectedLoss = annualLossByIssue(expectedReport);
    const auto optimisticLoss = annualLossByIssue(optimisticReport);

    for (const Issue& issue : issues) {
        if (!issue.id().has_value()) {
            throw DomainError("Senaryo analizine kaydedilmemiş (id'siz) sorun verilemez: " + issue.title());
        }
        const std::int64_t id = *issue.id();

        IssueScenarios scenarios;
        scenarios.issueId = id;
        scenarios.annualLossTl = {lookup(pessimisticLoss, id), lookup(expectedLoss, id),
                                  lookup(optimisticLoss, id)};

        // Senaryo tasarrufu = kayıp × oran. Net fayda = tasarruf − maliyet
        // (NetBenefitStrategy ile aynı formül, üç kez). Geri ödeme de aynı tasarruftan.
        const double cost = issue.solutionCost();
        const ScenarioValues savings = {
            scenarios.annualLossTl.pessimistic * remediableRatioFor(Scenario::Pessimistic, issue),
            scenarios.annualLossTl.expected * remediableRatioFor(Scenario::Expected, issue),
            scenarios.annualLossTl.optimistic * remediableRatioFor(Scenario::Optimistic, issue)};
        scenarios.netBenefitTl = {savings.pessimistic - cost, savings.expected - cost, savings.optimistic - cost};
        scenarios.robustness = classifyRobustness(scenarios.netBenefitTl);
        scenarios.payback = {calculatePayback(cost, savings.pessimistic), calculatePayback(cost, savings.expected),
                             calculatePayback(cost, savings.optimistic)};
        result.issues.push_back(scenarios);
    }
    return result;
}

} // namespace apppulse::application
