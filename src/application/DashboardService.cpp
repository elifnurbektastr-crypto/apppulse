#include "application/DashboardService.h"

#include "application/DisplayNames.h"

#include "application/AssumptionChanges.h"

#include "application/InvestmentLeakage.h"

#include <algorithm>
#include <map>
#include <iterator>
#include <string>
#include <utility>

namespace apppulse::application {

using namespace apppulse::domain;

DashboardService::DashboardService(const AnalyticsService& analytics, const ImprovementPlanner& planner,
                                   const ScenarioAnalyzer& scenarios, const ImpactReportService& impact,
                                   const IStructureRepository& structure, const IIssueRepository& issues)
    : analytics_(analytics)
    , planner_(planner)
    , scenarios_(scenarios)
    , impact_(impact)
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
                                      const Assumptions& assumptions, PriorityOrder order) const
{
    DashboardData data;
    data.order = order;
    double rawTl = 0.0;
    double weightedTl = 0.0;
    double measuredMinutes = 0.0;
    double totalMinutes = 0.0;
    std::vector<std::int64_t> selectedModules;
    std::map<std::int64_t, double> manualVolumes;
    std::map<std::int64_t, double> issueAnnualLoss;   // sorun -> yıllık ağırlıklı kayıp (çözülmüşler dahil)   // Tampon 14b: elle girilen yıllık işlem sayıları

    for (const Module& module : structure_.findModulesByApplication(applicationId)) {
        if (moduleId.has_value() && *module.id() != *moduleId) {
            continue;
        }
        selectedModules.push_back(*module.id());
        if (module.annualAttemptVolume().has_value()) {
            manualVolumes[*module.id()] = *module.annualAttemptVolume();
        }
        const ModuleLossReport report = analytics_.analyzeModule(
            *module.id(), periodStart, periodEnd, assumptions,
            AnnualizationInput{module.annualAttemptVolume(), std::nullopt});
        data.volumes.push_back({*module.id(), module.name(), report.volume});
        const std::vector<Issue> moduleIssues = issues_.findByModule(*module.id());
        // Tampon 18d: Yerler (modül × iş türü) ve orada kayıp alan sorunların adları.
        for (const TaskTypeLoss& place : report.byTaskType) {
            PlaceLoss loss;
            loss.moduleId = *module.id();
            loss.moduleName = module.name();
            loss.taskType = place.taskType;
            loss.attemptCount = place.attemptCount;
            loss.periodLostMinutes = place.totals.totalMinutes();
            loss.annualizedWeightedLossTl = place.totals.annualizedWeightedCostTl;
            for (const Issue& issue : moduleIssues) {
                if (issue.id() && place.issueIds.count(*issue.id()) > 0) {
                    loss.issueTitles.push_back(issue.title());
                }
            }
            data.lossByPlace.push_back(std::move(loss));
        }
        const ImprovementPlan plan = planner_.plan(report, moduleIssues);
        const ModuleScenarios scenarios = scenarios_.analyzeModule(report, moduleIssues, assumptions);

        data.annualizedWeightedLossTl += report.total.annualizedWeightedCostTl;
        data.annualLossRangeTl.pessimistic += scenarios.totalAnnualLossTl.pessimistic;
        data.annualLossRangeTl.expected += scenarios.totalAnnualLossTl.expected;
        data.annualLossRangeTl.optimistic += scenarios.totalAnnualLossTl.optimistic;
        data.unclassifiedAnnualizedLossTl += plan.unclassifiedAnnualizedLossTl;
        for (const IssueLoss& issueLoss : report.issues) {   // Tampon 20a: çözülmüş sorunların kaybı için
            issueAnnualLoss[issueLoss.issueId] += issueLoss.totals.annualizedWeightedCostTl;
        }
        rawTl += report.total.costTl;
        weightedTl += report.total.weightedCostTl;
        measuredMinutes += report.total.measuredMinutes;
        totalMinutes += report.total.totalMinutes();

        for (const ImprovementRecommendation& item : plan.items) {
            DashboardRow row;
            row.moduleId = *module.id();
            row.moduleName = module.name();
            row.item = item;
            // Bu sorunun senaryolarını bul (plan çözülmüş sorunları içermez; senaryolar hepsini içerir).
            const auto found = std::find_if(scenarios.issues.begin(), scenarios.issues.end(),
                [&](const IssueScenarios& s) { return s.issueId == item.issueId; });
            if (found != scenarios.issues.end()) {
                row.annualLossTl = found->annualLossTl;
                row.netBenefitTl = found->netBenefitTl;
                row.robustness = found->robustness;
                row.payback = found->payback;
            }
            const auto loss = std::find_if(report.issues.begin(), report.issues.end(),
                [&](const IssueLoss& l) { return l.issueId == item.issueId; });
            if (loss != report.issues.end()) {
                row.comparative = loss->comparative;
                row.lossUnseparated = loss->totals.mostlyUnseparated();
                row.comparativeAdjustmentAnnualTl = loss->totals.comparativeAdjustmentAnnualTl;
            }
            data.priorities.push_back(std::move(row));
        }
    }

    // Tampon 18d: Yerlerin payı ve sırası (en çok kaybettiren yer önce).
    for (PlaceLoss& place : data.lossByPlace) {
        if (data.annualizedWeightedLossTl > 0.0) {
            place.share = place.annualizedWeightedLossTl / data.annualizedWeightedLossTl;
        }
    }
    std::stable_sort(data.lossByPlace.begin(), data.lossByPlace.end(), [](const PlaceLoss& a, const PlaceLoss& b) {
        return a.annualizedWeightedLossTl > b.annualizedWeightedLossTl;
    });

    // Tampon: Önce/sonra etkisi. "Sonra" penceresi rapor döneminin sonunda kesilir.
    data.interventions = impact_.analyze(selectedModules, periodEnd, assumptions, manualVolumes);

    // İş birimi 5: yatırım sızıntısı (sınıflandırılmamış kayıp dahil toplam kayıp / yatırım).
    if (const auto application = structure_.findApplication(applicationId)) {
        data.investmentTl = application->investmentCost();
    }
    const auto expectedLeakage = leakageRatio(data.annualLossRangeTl.expected, data.investmentTl);
    if (expectedLeakage.has_value()) {
        data.leakage = ScenarioValues{*leakageRatio(data.annualLossRangeTl.pessimistic, data.investmentTl),
                                      *expectedLeakage,
                                      *leakageRatio(data.annualLossRangeTl.optimistic, data.investmentTl)};
        data.leakageIsModuleContribution = moduleId.has_value();
    }

    data.periodLostHours = totalMinutes / 60.0;
    data.periodRawLossTl = rawTl;
    data.periodWeightedLossTl = weightedTl;
    if (rawTl > 0.0) {
        data.weightedToRawRatio = weightedTl / rawTl;
    }
    if (totalMinutes > 0.0) {
        data.measuredShare = measuredMinutes / totalMinutes;
    }

    // Modüller arası öncelik: ImprovementPlanner ile aynı kural (puan ↓, kayıp ↓, sorun no ↑).
    // Geri ödeme sıralamasında önce süre (kısa önce, "geri ödenmez" en sonda), eşitse aynı kural.
    std::sort(data.priorities.begin(), data.priorities.end(), [order](const DashboardRow& a, const DashboardRow& b) {
        if (order == PriorityOrder::Payback && a.item.payback.sortKey() != b.item.payback.sortKey()) {
            return a.item.payback.sortKey() < b.item.payback.sortKey();
        }
        if (a.item.score != b.item.score) {
            return a.item.score > b.item.score;
        }
        if (a.item.annualizedWeightedLossTl != b.item.annualizedWeightedLossTl) {
            return a.item.annualizedWeightedLossTl > b.item.annualizedWeightedLossTl;
        }
        return a.item.issueId < b.item.issueId;
    });

    // Tüm açık sorunlar, yıllık kayba (şirkete maliyetine) göre büyükten küçüğe.
    // (Önceden yalnızca "en pahalı 3" idi; kullanıcı isteğiyle tüm sorunlar.) Kaybı 0 olanlar
    // da listelenir ve en sona düşer: "bu dönem kayıp ölçülmedi" de bir bilgidir.
    // Eşit kayıpta sıra sorun numarasına göre: her yenilemede aynı sıra (kararlı görünüm).
    // Öncelik sırası (net fayda) ile karşılaştırma panelde yapılır: en pahalı ≠ en öncelikli.
    data.issuesByLoss = data.priorities;
    std::sort(data.issuesByLoss.begin(), data.issuesByLoss.end(), [](const DashboardRow& a, const DashboardRow& b) {
        if (a.item.annualizedWeightedLossTl != b.item.annualizedWeightedLossTl) {
            return a.item.annualizedWeightedLossTl > b.item.annualizedWeightedLossTl;
        }
        return a.item.issueId < b.item.issueId;
    });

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
    // Tampon 20a: Plana girmeyen (çözülmüş) sorunların dönem kaybı. Kök neden dağılımı yalnızca açık
    // sorunları sayar (karar bunlar için); bu kayıp ayrı tutulur ki parçalar toplamı versin.
    for (const auto& [issueId, loss] : issueAnnualLoss) {
        const bool planned = std::any_of(data.priorities.begin(), data.priorities.end(),
                                         [id = issueId](const DashboardRow& r) { return r.item.issueId == id; });
        if (!planned) {
            data.resolvedAnnualizedLossTl += loss;
        }
    }

    // stable_sort: Kaybı eşit nedenler (örn. ikisi de 0) yukarıdaki sabit sırada kalsın.
    std::stable_sort(data.lossByRootCause.begin(), data.lossByRootCause.end(),
                     [](const RootCauseLoss& a, const RootCauseLoss& b) {
                         return a.annualizedWeightedLossTl > b.annualizedWeightedLossTl;
                     });

    return data;
}

Evidence evidenceFor(const DashboardRow& row)
{
    Evidence evidence;
    for (const ComparisonPart& part : row.comparative.parts) {
        evidence.observations += part.errorCount;
    }
    evidence.level = evidence.observations < kInsufficientEvidenceBelow ? EvidenceLevel::Insufficient
                   : evidence.observations < kSufficientEvidenceFrom   ? EvidenceLevel::Limited
                                                                       : EvidenceLevel::Sufficient;
    return evidence;
}

std::vector<std::string> rowWarnings(const DashboardRow& row)
{
    std::vector<std::string> warnings;
    // Tampon 21d: az veri. Önce gelir: diğer uyarılardan bağımsız olarak kararın zemini zayıf.
    const Evidence evidence = evidenceFor(row);
    if (evidence.level == EvidenceLevel::Insufficient) {
        warnings.push_back("Az veri (" + std::to_string(evidence.observations) + " gözlem): karar kesin değil");
    }
    if (row.item.solutionCostMissing) {
        warnings.push_back("Maliyet girilmemiş olabilir");
    }
    if (row.lossUnseparated) {
        warnings.push_back("Kayıp ayrıştırılamadı (birlikte görülüyor)");
    }
    if (row.comparativeAdjustmentAnnualTl > 0.0) {
        warnings.push_back("Karşılaştırmalı tahminle düzeltildi (+" + turkishNumber(row.comparativeAdjustmentAnnualTl, 0)
                           + " TL/yıl)");
    }
    return warnings;
}

std::string rowWarningText(const DashboardRow& row)
{
    std::string text;
    for (const std::string& warning : rowWarnings(row)) {
        if (!text.empty()) {
            text += "; ";
        }
        text += warning;
    }
    return text;
}

std::string annualVolumeNote(const std::vector<ModuleVolume>& volumes)
{
    if (volumes.empty()) {
        return "";
    }
    if (volumes.size() == 1) {
        const AnnualVolume& v = volumes.front().volume;
        std::string note = "Yıllık hacim: " + turkishNumber(v.annualAttempts, 0) + " iş (" + volumeSourceText(v) + ")";
        if (v.seasonalityWarning && v.intensityRatio.has_value()) {
            note = "⚠ Dönem tipik olmayabilir: günlük iş hacmi geçmişin " + turkishNumber(*v.intensityRatio, 2)
                 + " katı. " + note;
        }
        return note;
    }
    int warnings = 0;
    int manual = 0;
    for (const ModuleVolume& m : volumes) {
        warnings += m.volume.seasonalityWarning ? 1 : 0;
        manual += m.volume.source == VolumeSource::Manual ? 1 : 0;
    }
    std::string note = "Yıllık hacim modül başına";
    if (manual > 0) {
        note += " (" + std::to_string(manual) + " modülde elle girilen)";
    }
    if (warnings > 0) {
        note = "⚠ " + std::to_string(warnings) + " modülde dönem tipik olmayabilir. " + note;
    }
    return note;
}

namespace {

// "2026-11-01T00:00:00" -> (2026, 11) ve ayın ilk anı mı?
bool isMonthStart(const DateTime& t, int& year, int& month)
{
    const std::string text = t.toString();
    year = std::stoi(text.substr(0, 4));
    month = std::stoi(text.substr(5, 2));
    return text.substr(8) == "01T00:00:00";
}

// Önceki dönem: [start, end) tam bir takvim ayıysa önceki ay; değilse aynı uzunlukta hemen önceki dönem.
std::pair<DateTime, DateTime> previousPeriod(const DateTime& start, const DateTime& end)
{
    int y = 0;
    int m = 0;
    int ey = 0;
    int em = 0;
    if (isMonthStart(start, y, m) && isMonthStart(end, ey, em) && (ey * 12 + em) == (y * 12 + m) + 1) {
        const int prevMonth = m == 1 ? 12 : m - 1;
        const int prevYear = m == 1 ? y - 1 : y;
        return {DateTime(prevYear, prevMonth, 1), start};
    }
    return {start.plusMinutes(-start.minutesUntil(end)), start};
}

} // namespace

DashboardTrend DashboardService::buildTrend(std::int64_t applicationId, std::optional<std::int64_t> moduleId,
                                            const DateTime& periodStart, const DateTime& periodEnd,
                                            const Assumptions& assumptions, int weekCount) const
{
    constexpr double kWeekMinutes = 7.0 * 24.0 * 60.0;
    std::vector<Module> modules;
    for (const Module& module : structure_.findModulesByApplication(applicationId)) {
        if (!moduleId.has_value() || *module.id() == *moduleId) {
            modules.push_back(module);
        }
    }

    DashboardTrend trend;
    for (int i = weekCount; i >= 1; --i) {
        TrendWeek week{periodEnd.plusMinutes(-kWeekMinutes * i)};
        const DateTime weekEnd = week.start.plusMinutes(kWeekMinutes);
        for (const Module& module : modules) {
            const ModuleLossReport report = analytics_.analyzeModule(
                *module.id(), week.start, weekEnd, assumptions,
                AnnualizationInput{module.annualAttemptVolume(), std::nullopt});
            week.attemptCount += report.attemptCount;
            week.lostHours += report.total.totalMinutes() / 60.0;
            week.weightedLossTl += report.total.weightedCostTl;
        }
        trend.weeks.push_back(week);
    }

    const auto [previousStart, previousEnd] = previousPeriod(periodStart, periodEnd);
    int previousAttempts = 0;
    double previousAnnual = 0.0;
    double previousMinutes = 0.0;
    for (const Module& module : modules) {
        const ModuleLossReport report = analytics_.analyzeModule(
            *module.id(), previousStart, previousEnd, assumptions,
            AnnualizationInput{module.annualAttemptVolume(), std::nullopt});
        previousAttempts += report.attemptCount;
        previousAnnual += report.total.annualizedWeightedCostTl;
        previousMinutes += report.total.totalMinutes();
    }
    if (previousAttempts > 0) {
        trend.previousAnnualLossTl = previousAnnual;
        trend.previousLostHours = previousMinutes / 60.0;
    }
    return trend;
}

LossBreakdown explainAnnualLoss(const DashboardData& data, const Assumptions& assumptions)
{
    LossBreakdown b;
    b.lostMinutes = data.periodLostHours * 60.0;
    b.hourlyCostTl = assumptions.hourlyCost();
    b.rawTl = data.periodRawLossTl;
    b.weightedTl = data.periodWeightedLossTl;
    b.annualTl = data.annualizedWeightedLossTl;
    if (b.rawTl > 0.0) {
        b.weightRatio = b.weightedTl / b.rawTl;
    }
    if (b.weightedTl > 0.0) {
        b.annualFactor = b.annualTl / b.weightedTl;
    }
    return b;
}

} // namespace apppulse::application
