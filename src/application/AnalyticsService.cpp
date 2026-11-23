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

// Tampon 15: Sorunun hatasının görüldüğü denemelerin yarıdan fazlasında başka bir sorun da
// var mı? O zaman "hatalı − hatasız" farkı öteki sorunun etkisini ölçer; karşılaştırmalı
// düzeltme yapılmaz. (S2'nin etkisiz B'si: hatalarının %87'si A ile birlikte; kontrol "atama
// düşük" der ama yanlış yönde. "Ayrıştırılamadı" koruması (Tampon 13) paylara baktığı için
// HİÇ pay almamış bir sorunu yakalayamaz; bu koruma denemelere bakar.)
bool mostlyCoOccurring(const std::vector<const TaskAttempt*>& attempts, std::int64_t issueId)
{
    int withIssue = 0;
    int withOthers = 0;
    for (const TaskAttempt* attempt : attempts) {
        const std::vector<IssueKey> keys = splittingIssueKeys(*attempt);
        if (std::find(keys.begin(), keys.end(), IssueKey{issueId}) != keys.end()) {
            ++withIssue;
            withOthers += keys.size() > 1 ? 1 : 0;
        }
    }
    return withIssue > 0 && withOthers * 2 > withIssue;
}

void annualize(LossTotals& totals, double factor)
{
    // Aylık kayıp ile yıllık çözüm maliyeti doğrudan karşılaştırılmaz (Bölüm 7.4);
    // önce yıllık ölçeğe çeviriyoruz. Çarpan iş hacminden gelir (Tampon 14, S4).
    totals.annualizedWeightedCostTl = totals.weightedCostTl * factor;
    totals.comparativeAdjustmentAnnualTl = totals.comparativeAdjustmentWeightedTl * factor;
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

    // 3c) Dağıtma -> TL. Her pay hem sorununa hem de denemenin İŞ TÜRÜNE yazılır (Tampon 18d:
    //     "nerede kaybediliyor?" - kaybın gerçekleştiği ekran / süreç).
    std::map<std::int64_t, LossTotals> byIssue;
    std::map<std::string, TaskTypeLoss> byTaskType;
    for (const MeasuredAttempt& item : measured) {
        TaskTypeLoss& place = byTaskType[item.attempt->taskType()];
        ++place.attemptCount;
        for (const LossShare& share : allocateLoss(*item.attempt, item.loss, assumptions, effects)) {
            LossTotals& target = share.issueId.has_value() ? byIssue[*share.issueId]
                                                           : report.unclassified;
            addShare(target, share, costCalculator_, assumptions);
            addShare(report.total, share, costCalculator_, assumptions);
            addShare(place.totals, share, costCalculator_, assumptions);
            if (share.issueId.has_value()) {
                place.issueIds.insert(*share.issueId);
            }
        }
    }

    // 4) Sorun sorun: karşılaştırmalı kontrol, gerekirse S3 düzeltmesi; sonra yıllıklandır ve
    //    "en pahalı önce" sırala. (Düzeltme toplamı değiştirdiği için yıllıklandırma en sonda.)
    report.annualization = annualization;
    report.volume = estimateAnnualVolume(all, periodStart, periodEnd, annualization);
    const double factor = report.volume.factor();

    // Tampon 15: Hatası dönemde görülen ama HİÇ pay almamış sorunlar (bütün hatalı denemeleri
    // eşiğin altında kalmış: S3'ün en uç hâli). Bunlar rapora girmediği için kontrol de
    // çalışmazdı; düzeltme tam en çok gerektiği yerde devreye girmezdi. Kontrol "atama düşük"
    // derse rapora (boş toplamlarla) eklenir; aksi hâlde eskisi gibi raporda yer almaz.
    std::set<std::int64_t> seenIssues;
    for (const TaskAttempt* attempt : inPeriod) {
        for (const auto& event : attempt->events()) {
            if (event->type() == EventType::Friction && event->issueId().has_value()) {
                seenIssues.insert(*event->issueId());
            }
        }
    }
    for (std::int64_t issueId : seenIssues) {
        if (byIssue.count(issueId) == 0 && !mostlyCoOccurring(inPeriod, issueId)
            && compareIssueLoss(inPeriod, issueId, 0.0, assumptions, bandsByTaskType).consistency
                   == Consistency::AssignmentLow) {
            byIssue[issueId] = LossTotals{};
        }
    }

    for (auto& [issueId, totals] : byIssue) {   // yapılandırılmış bağlama (C++17)
        // Tampon 9: aynı dönem denemeleriyle bağımsız kontrol (atanan ölçülmüş dakikaya karşı).
        ComparativeCheck check =
            compareIssueLoss(inPeriod, issueId, totals.measuredMinutes, assumptions, bandsByTaskType);
        if (totals.mostlyUnseparated()) {
            // Tampon 13, karar 4: Hatalı denemelerin çoğunda başka bir sorun da var; kontrol
            // iki sorunun ortak etkisini ölçer, bu sorununkini değil. Oran yanıltıcı olur.
            check.consistency = Consistency::Inseparable;
            check.ratio.reset();
        }
        // Tampon 15 (S3, onaylı 5 karar): Kontrol yeterli veriyle "atama düşük" diyorsa, eşiğin
        // altında kalan hafif yavaşlamalar kaçıyor demektir. Fark (karşılaştırmalı − atanan)
        // TAHMİN olarak eklenir; ölçülen kayıp silinmez. Güven katsayısı otomatik ölçümünkü
        // (zaman damgalarından hesaplanır). Kontrolün sonucu (etiket, oran) DÜZELTME ÖNCESİ
        // hâliyle kalır: düzeltmenin neden yapıldığı görünsün. Sınır: Bu sorun için kontrol
        // artık bağımsız bir doğrulama değil, düzeltmenin kaynağıdır.
        // "Atama düşük" ancak yeterli veriyle çıkar (aksi hâlde "yetersiz veri"); "belirsiz"
        // olan sorunlar yukarıda zaten ayrıldı; hatası çoğunlukla başka bir sorunla birlikte
        // görülen sorun da düzeltilmez (mostlyCoOccurring).
        if (check.consistency == Consistency::AssignmentLow && !mostlyCoOccurring(inPeriod, issueId)) {
            const double extra = check.comparativeMinutes - totals.measuredMinutes;
            if (extra > 0.0) {
                const LossShare adjustment{issueId, extra, DataSource::Otomatik, LossBasis::Estimated};
                addShare(totals, adjustment, costCalculator_, assumptions);
                addShare(report.total, adjustment, costCalculator_, assumptions);
                // Tampon 18d: Düzeltme, sorunun hatalı denemelerinin iş türlerine hatalı deneme
                // sayısıyla orantılı dağıtılır (karşılaştırma da iş türü başına yapılıyor).
                int errorAttempts = 0;
                for (const ComparisonPart& part : check.parts) {
                    errorAttempts += part.sufficient ? part.errorCount : 0;
                }
                for (const ComparisonPart& part : check.parts) {
                    if (part.sufficient && errorAttempts > 0) {
                        LossShare piece = adjustment;
                        piece.minutes = extra * part.errorCount / errorAttempts;
                        TaskTypeLoss& place = byTaskType[part.taskType];
                        addShare(place.totals, piece, costCalculator_, assumptions);
                        place.issueIds.insert(issueId);
                    }
                }
                totals.comparativeAdjustmentMinutes = extra;
                totals.comparativeAdjustmentWeightedTl =
                    costCalculator_.weightedCostTl(extra, DataSource::Otomatik, assumptions);
            }
        }
        annualize(totals, factor);
        report.issues.push_back({issueId, totals, std::move(check)});
    }
    annualize(report.total, factor);
    annualize(report.unclassified, factor);
    for (auto& [taskType, place] : byTaskType) {
        place.taskType = taskType;
        annualize(place.totals, factor);
        report.byTaskType.push_back(std::move(place));
    }
    std::stable_sort(report.byTaskType.begin(), report.byTaskType.end(),
                     [](const TaskTypeLoss& a, const TaskTypeLoss& b) {
                         return a.totals.annualizedWeightedCostTl > b.totals.annualizedWeightedCostTl;
                     });
    std::sort(report.issues.begin(), report.issues.end(),
              [](const IssueLoss& a, const IssueLoss& b) {
                  return a.totals.weightedCostTl > b.totals.weightedCostTl;
              });

    return report;
}

} // namespace apppulse::application
