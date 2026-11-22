#include "application/AnalyticsService.h"

#include "application/IssueEffects.h"
#include "application/LossAllocation.h"
#include "application/LossCalculator.h"
#include "application/SizeBands.h"
#include "domain/DomainError.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

constexpr double kMinutesPerDay = 24.0 * 60.0;

// Bir kayıp payını bir toplama ekler (sorun, sınıflandırılmamış ya da genel toplam).
// Dayanak payın kendisinden gelir (Tampon 8: ölçülen bir denemedeki sistem dışı süre tahmindir).
void addShare(LossTotals& totals, const LossShare& share, const ICostCalculator& cost,
              const Assumptions& assumptions)
{
    if (share.basis == LossBasis::Measured) {
        totals.measuredMinutes += share.minutes;
        if (share.unseparated) {
            totals.unseparatedMinutes += share.minutes;
        }
    } else {
        totals.estimatedMinutes += share.minutes;
    }
    totals.costTl += cost.costTl(share.minutes, assumptions);
    totals.weightedCostTl += cost.weightedCostTl(share.minutes, share.source, assumptions);
}

void annualize(LossTotals& totals, double factor)
{
    // Aylık kayıp ile yıllık çözüm maliyeti doğrudan karşılaştırılmaz (Bölüm 7.4);
    // önce yıllık ölçeğe çeviriyoruz. Çarpan iş hacminden gelir (Tampon 14, S4).
    totals.annualizedWeightedCostTl = totals.weightedCostTl * factor;
}

} // namespace (anonim)

AnalyticsService::AnalyticsService(const ITaskAttemptRepository& attempts,
                                   const IBaselineCalculator& baselineCalculator,
                                   const ICostCalculator& costCalculator)
    : attempts_(attempts)
    , baselineCalculator_(baselineCalculator)
    , costCalculator_(costCalculator)
{
}

ModuleLossReport AnalyticsService::analyzeModule(std::int64_t moduleId, const DateTime& periodStart,
                                                 const DateTime& periodEnd,
                                                 const Assumptions& assumptions,
                                                 const AnnualizationInput& annualization) const
{
    if (!(periodStart < periodEnd)) {
        throw DomainError("Rapor dönemi geçersiz: bitiş, başlangıçtan sonra olmalı");
    }

    ModuleLossReport report(moduleId, periodStart, periodEnd);
    report.periodDays = periodStart.minutesUntil(periodEnd) / kMinutesPerDay;

    // 1) Tüm geçmiş (baseline için) ve dönemdekiler (analiz için).
    const std::vector<TaskAttempt> all = attempts_.findByModule(moduleId);
    std::vector<const TaskAttempt*> inPeriod;   // kopya değil, işaretçi: TaskAttempt kopyalanamaz
    std::set<std::string> taskTypes;            // std::set: her iş türü bir kez, sıralı
    for (const TaskAttempt& attempt : all) {
        if (periodStart <= attempt.startedAt() && attempt.startedAt() < periodEnd) {
            inPeriod.push_back(&attempt);
            taskTypes.insert(attempt.taskType());
        }
    }

    // 2) Beklenen süre: iş türü başına BİR KEZ (her deneme için değil).
    std::map<std::string, std::optional<double>> expectedByTaskType;
    std::map<std::string, SizeBands> bandsByTaskType;   // Tampon 12: iş büyüklüğü grupları (varsa)
    for (const std::string& taskType : taskTypes) {
        const auto expected = baselineCalculator_.expectedMinutes(moduleId, taskType, all, assumptions);
        expectedByTaskType[taskType] = expected;
        bandsByTaskType[taskType] = buildSizeBands(all, moduleId, taskType, assumptions);
        report.baselines.push_back({taskType, expected});
    }

    // 3a) Deneme deneme kayıp (her deneme bir kez).
    std::vector<MeasuredAttempt> measured;
    measured.reserve(inPeriod.size());
    for (const TaskAttempt* attempt : inPeriod) {
        ++report.attemptCount;
        // Beklenen süre DENEME başına: büyüklüğü biliniyorsa kendi grubunun medyanı (Tampon 12),
        // değilse iş türünün genel beklenen süresi (eski davranış).
        const AttemptLoss loss = calculateAttemptLoss(
            *attempt,
            expectedMinutesFor(*attempt, expectedByTaskType.at(attempt->taskType()),
                               bandsByTaskType.at(attempt->taskType())),
            assumptions);

        switch (loss.basis) {
        case LossBasis::Outlier:   ++report.outlierCount; break;
        case LossBasis::Measured:  ++report.slowAttemptCount; break;
        case LossBasis::Estimated: ++report.estimatedAttemptCount; break;
        case LossBasis::NotSlow:   break;
        }
        measured.push_back({attempt, loss});
    }

    // 3b) Tampon 13 (S2): Her sorunun tek başına etkisi, aynı dönemin denemelerinden.
    // Dağıtmadan ÖNCE bütün dönem gerekir; bu yüzden kayıp ve dağıtma iki ayrı tur.
    const IssueEffects effects = estimateIssueEffects(measured);

    // 3c) Dağıtma -> TL
    std::map<std::int64_t, LossTotals> byIssue;
    for (const MeasuredAttempt& item : measured) {
        for (const LossShare& share : allocateLoss(*item.attempt, item.loss, assumptions, effects)) {
            LossTotals& target = share.issueId.has_value() ? byIssue[*share.issueId]
                                                           : report.unclassified;
            addShare(target, share, costCalculator_, assumptions);
            addShare(report.total, share, costCalculator_, assumptions);
        }
    }

    // 4) Yıllıklandır ve "en pahalı önce" sırala.
    report.annualization = annualization;
    report.volume = estimateAnnualVolume(all, periodStart, periodEnd, annualization);
    const double factor = report.volume.factor();
    annualize(report.total, factor);
    annualize(report.unclassified, factor);
    for (auto& [issueId, totals] : byIssue) {   // yapılandırılmış bağlama (C++17)
        annualize(totals, factor);
        // Tampon 9: aynı dönem denemeleriyle bağımsız kontrol (atanan ölçülmüş dakikaya karşı).
        ComparativeCheck check =
            compareIssueLoss(inPeriod, issueId, totals.measuredMinutes, assumptions, bandsByTaskType);
        if (totals.mostlyUnseparated()) {
            // Tampon 13, karar 4: Hatalı denemelerin çoğunda başka bir sorun da var; kontrol
            // iki sorunun ortak etkisini ölçer, bu sorununkini değil. Oran yanıltıcı olur.
            check.consistency = Consistency::Inseparable;
            check.ratio.reset();
        }
        report.issues.push_back({issueId, totals, std::move(check)});
    }
    std::sort(report.issues.begin(), report.issues.end(),
              [](const IssueLoss& a, const IssueLoss& b) {
                  return a.totals.weightedCostTl > b.totals.weightedCostTl;
              });

    return report;
}

} // namespace apppulse::application
