#include "application/ImpactReportService.h"

#include "domain/DomainError.h"

#include <algorithm>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

constexpr double kMinutesPerDay = 24.0 * 60.0;

struct WindowResult {
    double days = 0.0;
    int attempts = 0;
    double annualLossTl = 0.0;
};

// [start, end) penceresinde bu sorunun yıllık ağırlıklı kaybı. Pencere boşsa sıfırlar.
// Tampon 14: Hacim geçmişi iki pencere için de AYNI tarihe (veri sonu) kadar sayılır; böylece
// "önce" ve "sonra" aynı yıllık hacimle çevrilir ve yoğunluk farkı tasarruf gibi görünmez.
WindowResult analyzeWindow(const AnalyticsService& analytics, std::int64_t moduleId, std::int64_t issueId,
                           const DateTime& start, const DateTime& end, const Assumptions& assumptions,
                           const AnnualizationInput& annualization)
{
    WindowResult result;
    if (!(start < end)) {
        return result;   // veri yok (örn. iyileştirme veri sonundan sonra)
    }
    const ModuleLossReport report =
        analytics.analyzeModule(moduleId, start, end, assumptions, annualization);
    result.days = report.periodDays;
    result.attempts = report.attemptCount;
    const auto found = std::find_if(report.issues.begin(), report.issues.end(),
                                    [issueId](const IssueLoss& loss) { return loss.issueId == issueId; });
    if (found != report.issues.end()) {
        result.annualLossTl = found->totals.annualizedWeightedCostTl;
    }
    return result;
}

// [start, end) penceresinde bu sorunun yıllıklandırılmamış ağırlıklı kaybı.
WeeklyLoss analyzeWeek(const AnalyticsService& analytics, std::int64_t moduleId, std::int64_t issueId,
                       const DateTime& start, const DateTime& end, const Assumptions& assumptions)
{
    WeeklyLoss week;
    week.weekStart = start;
    const ModuleLossReport report = analytics.analyzeModule(moduleId, start, end, assumptions);
    week.attempts = report.attemptCount;
    const auto found = std::find_if(report.issues.begin(), report.issues.end(),
                                    [issueId](const IssueLoss& loss) { return loss.issueId == issueId; });
    if (found != report.issues.end()) {
        week.weightedLossTl = found->totals.weightedCostTl;
    }
    return week;
}

} // namespace (anonim)

std::vector<DateTime> fullWeekStarts(const DateTime& dataStart, const DateTime& dataEnd)
{
    constexpr double kMinutesPerWeek = 7.0 * kMinutesPerDay;
    // dataStart'ın gece yarısı, sonra ilk Pazartesi. O Pazartesi dataStart'tan önce kalırsa
    // (dataStart Pazartesi 09:00 gibi) o hafta tam değildir: bir sonrakine geç.
    // Not: minuteOfDay tam dakika verir; saniyeli bir başlangıçta "gece yarısı" birkaç saniye
    // kayar ve aşağıdaki kontrol o haftayı da atlar. Güvenli taraf: hafta eksik sayılmaz, atlanır.
    const DateTime midnight = dataStart.plusMinutes(-static_cast<double>(dataStart.minuteOfDay()));
    const int daysToMonday = (8 - dataStart.isoWeekday()) % 7;
    DateTime start = midnight.plusMinutes(daysToMonday * kMinutesPerDay);
    if (start < dataStart) {
        start = start.plusMinutes(kMinutesPerWeek);
    }
    std::vector<DateTime> starts;
    while (!(dataEnd < start.plusMinutes(kMinutesPerWeek))) {   // start + 7 gün <= dataEnd
        starts.push_back(start);
        start = start.plusMinutes(kMinutesPerWeek);
    }
    return starts;
}

ImpactReportService::ImpactReportService(const AnalyticsService& analytics, const ITaskAttemptRepository& attempts,
                                         const IIssueRepository& issues,
                                         const IInterventionRepository& interventions, double windowDays,
                                         double minimumDays, int minimumAttempts)
    : analytics_(analytics)
    , attempts_(attempts)
    , issues_(issues)
    , interventions_(interventions)
    , windowDays_(windowDays)
    , minimumDays_(minimumDays)
    , minimumAttempts_(minimumAttempts)
{
    if (windowDays_ <= 0.0 || minimumDays_ < 0.0 || minimumAttempts_ < 0) {
        throw DomainError("Önce/sonra penceresi ve eşikleri geçersiz");
    }
}

std::vector<InterventionImpact> ImpactReportService::analyze(const std::vector<std::int64_t>& moduleIds,
                                                             const DateTime& dataEnd,
                                                             const Assumptions& assumptions,
                                                             const std::map<std::int64_t, double>& manualVolumes) const
{
    std::vector<InterventionImpact> impacts;
    for (std::int64_t moduleId : moduleIds) {
        const std::vector<Intervention> interventions = interventions_.findByModule(moduleId);
        // Tampon 14: İki pencere aynı yıllık hacimle (elle girilen ya da veri sonuna kadarki geçmiş).
        const auto manual = manualVolumes.find(moduleId);
        const AnnualizationInput annualization{
            manual == manualVolumes.end() ? std::nullopt : std::optional<double>(manual->second), dataEnd};
        if (interventions.empty()) {
            continue;
        }
        // Verinin başladığı an: modülün en erken denemesi. "Önce" penceresi bunun gerisine gidemez.
        const std::vector<TaskAttempt> all = attempts_.findByModule(moduleId);
        if (all.empty()) {
            continue;
        }
        const DateTime dataStart = std::min_element(all.begin(), all.end(),
            [](const TaskAttempt& a, const TaskAttempt& b) { return a.startedAt() < b.startedAt(); })->startedAt();

        for (const Intervention& intervention : interventions) {
            const DateTime& applied = intervention.appliedAt();
            if (!(applied < dataEnd)) {
                continue;   // henüz "sonra" verisi olamaz
            }
            const std::optional<Issue> issue = issues_.findById(intervention.issueId());
            if (!issue.has_value()) {
                continue;
            }

            // Eşit pencereler (karar 1), veri sınırlarında kesilmiş.
            const DateTime beforeStart = std::max(applied.plusMinutes(-windowDays_ * kMinutesPerDay), dataStart);
            const DateTime afterEnd = std::min(applied.plusMinutes(windowDays_ * kMinutesPerDay), dataEnd);
            const WindowResult before = analyzeWindow(analytics_, moduleId, intervention.issueId(), beforeStart,
                                                      applied, assumptions, annualization);
            const WindowResult after = analyzeWindow(analytics_, moduleId, intervention.issueId(), applied,
                                                     afterEnd, assumptions, annualization);

            InterventionImpact impact;
            impact.interventionId = intervention.id().value_or(0);
            impact.issueId = intervention.issueId();
            impact.moduleId = moduleId;
            impact.issueTitle = issue->title();
            impact.appliedAt = applied;
            impact.note = intervention.note();
            impact.beforeDays = before.days;
            impact.afterDays = after.days;
            impact.beforeAttempts = before.attempts;
            impact.afterAttempts = after.attempts;
            impact.beforeAnnualLossTl = before.annualLossTl;
            impact.afterAnnualLossTl = after.annualLossTl;
            impact.realizedAnnualSavingsTl = before.annualLossTl - after.annualLossTl;
            impact.estimatedAnnualSavingsTl = before.annualLossTl * issue->remediableRatio();

            // Karar 2: Her iki pencerede de yeterli gün ve deneme olmalı.
            impact.sufficientData = before.days >= minimumDays_ && after.days >= minimumDays_
                                 && before.attempts >= minimumAttempts_ && after.attempts >= minimumAttempts_;
            if (impact.sufficientData && impact.estimatedAnnualSavingsTl > 0.0) {
                impact.realizationRate = impact.realizedAnnualSavingsTl / impact.estimatedAnnualSavingsTl;
            }

            // Grafik serisi: Her hafta için aynı analiz servisi (aynı kayıp kuralları).
            // Neden ayrı ayrı çağrı? Basit ve doğru; demo boyutunda (8 hafta) hız sorunu yok.
            // Alternatif: denemeleri bir kez çekip haftalara bölmek (daha hızlı, ama kayıp
            // dağıtma kurallarını burada yeniden yazmak gerekirdi).
            for (const DateTime& weekStart : fullWeekStarts(dataStart, dataEnd)) {
                impact.weekly.push_back(analyzeWeek(analytics_, moduleId, intervention.issueId(), weekStart,
                                                    weekStart.plusMinutes(7.0 * kMinutesPerDay), assumptions));
            }
            impacts.push_back(impact);
        }
    }
    std::sort(impacts.begin(), impacts.end(), [](const InterventionImpact& a, const InterventionImpact& b) {
        return a.appliedAt < b.appliedAt;
    });
    return impacts;
}

} // namespace apppulse::application
