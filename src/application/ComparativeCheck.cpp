#include "application/ComparativeCheck.h"

#include "application/AttemptRules.h"
#include "application/Statistics.h"

#include <algorithm>
#include <array>
#include <map>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

bool hasFrictionFor(const TaskAttempt& attempt, std::int64_t issueId)
{
    return std::any_of(attempt.events().begin(), attempt.events().end(), [issueId](const auto& event) {
        return event->type() == EventType::Friction && event->issueId() == issueId;
    });
}

// Hatalı grup: bu sorunun hatası var, iş TAMAMLANMIŞ (terk değil), süre biliniyor, aykırı değil.
bool isErrorSample(const TaskAttempt& attempt, std::int64_t issueId, const Assumptions& assumptions)
{
    return hasFrictionFor(attempt, issueId) && attempt.outcome() != TaskOutcome::Terk
        && attempt.durationMinutes().has_value() && !isOutlier(attempt, assumptions);
}

} // namespace (anonim)

namespace {

// Tampon 12b: Büyüklük gruplarının İÇİNDE karşılaştırma. Hatalı denemelerin hepsinin büyüklüğü
// biliniyor ve hatalı deneme olan her grupta en az 5 hatasız + 5 hatalı varsa toplam
// karşılaştırmalı tahmin döner; aksi hâlde boş (çağıran gruplanmamış karşılaştırmaya düşer).
std::optional<double> stratifiedComparison(const std::vector<const TaskAttempt*>& errors,
                                           const std::vector<const TaskAttempt*>& clean, const SizeBands& bands)
{
    if (!bands.active()) {
        return std::nullopt;
    }
    std::array<std::vector<double>, kSizeBandCount> errorByBand;
    std::array<std::vector<double>, kSizeBandCount> cleanByBand;
    for (const TaskAttempt* attempt : errors) {
        if (!attempt->workUnits().has_value()) {
            return std::nullopt;   // büyüklüğü bilinmeyen hatalı deneme: gruplanamaz
        }
        errorByBand[static_cast<std::size_t>(*bands.bandOf(*attempt->workUnits()))].push_back(*attempt->durationMinutes());
    }
    for (const TaskAttempt* attempt : clean) {
        if (attempt->workUnits().has_value()) {
            cleanByBand[static_cast<std::size_t>(*bands.bandOf(*attempt->workUnits()))].push_back(
                *attempt->durationMinutes());
        }
    }
    double total = 0.0;
    for (std::size_t b = 0; b < errorByBand.size(); ++b) {
        if (errorByBand[b].empty()) {
            continue;
        }
        constexpr auto minimum = static_cast<std::size_t>(kMinimumComparisonGroup);
        if (errorByBand[b].size() < minimum || cleanByBand[b].size() < minimum) {
            return std::nullopt;
        }
        const double count = static_cast<double>(errorByBand[b].size());
        total += (*median(std::move(errorByBand[b])) - *median(std::move(cleanByBand[b]))) * count;
    }
    return total;
}

} // namespace (anonim)

ComparativeCheck compareIssueLoss(const std::vector<const TaskAttempt*>& periodAttempts, std::int64_t issueId,
                                  double assignedMeasuredMinutes, const Assumptions& assumptions,
                                  const std::map<std::string, SizeBands>& bandsByTaskType)
{
    // 1) Sorunun hatasının görüldüğü iş türleri (std::map: iş türü adına göre sıralı).
    std::map<std::string, std::vector<const TaskAttempt*>> errorAttempts;
    for (const TaskAttempt* attempt : periodAttempts) {
        if (isErrorSample(*attempt, issueId, assumptions)) {
            errorAttempts[attempt->taskType()].push_back(attempt);
        }
    }

    ComparativeCheck check;
    check.assignedMinutes = assignedMeasuredMinutes;
    bool anySufficient = false;
    for (const auto& [taskType, errors] : errorAttempts) {
        // 2) Aynı iş türünün temiz denemeleri (beklenen süre için kullanılan tanımın aynısı).
        std::vector<const TaskAttempt*> clean;
        for (const TaskAttempt* attempt : periodAttempts) {
            if (isEligibleForBaseline(*attempt, attempt->moduleId(), taskType, assumptions)) {
                clean.push_back(attempt);
            }
        }
        std::vector<double> cleanMinutes;
        std::vector<double> errorMinutes;
        for (const TaskAttempt* a : clean) {
            cleanMinutes.push_back(*a->durationMinutes());
        }
        for (const TaskAttempt* a : errors) {
            errorMinutes.push_back(*a->durationMinutes());
        }
        ComparisonPart part;
        part.taskType = taskType;
        part.cleanCount = static_cast<int>(cleanMinutes.size());
        part.errorCount = static_cast<int>(errorMinutes.size());
        part.cleanMedian = median(std::move(cleanMinutes));
        part.errorMedian = median(std::move(errorMinutes));

        // 3) Önce büyüklük gruplarının içinde (Tampon 12b); olmazsa iş türü genelinde.
        const auto bands = bandsByTaskType.find(taskType);
        const std::optional<double> stratified =
            bands == bandsByTaskType.end() ? std::nullopt : stratifiedComparison(errors, clean, bands->second);
        if (stratified.has_value()) {
            part.stratified = true;
            part.sufficient = true;
            anySufficient = true;
            check.comparativeMinutes += *stratified;
        } else {
            part.sufficient =
                part.cleanCount >= kMinimumComparisonGroup && part.errorCount >= kMinimumComparisonGroup;
            if (part.sufficient) {
                anySufficient = true;
                check.comparativeMinutes += (*part.errorMedian - *part.cleanMedian) * part.errorCount;
            }
        }
        check.parts.push_back(part);
    }

    // 3) Etiket. Karşılaştırmalı tahmin <= 0 ise (hatalı denemeler hatasızlardan yavaş değil)
    //    oran tanımsızdır; atanan kayıp varsa bu "atama yüksek olabilir" demektir.
    if (!anySufficient) {
        check.consistency = Consistency::InsufficientData;
    } else if (check.comparativeMinutes <= 0.0) {
        check.consistency = check.assignedMinutes > 0.0 ? Consistency::AssignmentHigh : Consistency::Consistent;
    } else {
        check.ratio = check.assignedMinutes / check.comparativeMinutes;
        if (*check.ratio > kConsistencyFactor) {
            check.consistency = Consistency::AssignmentHigh;
        } else if (*check.ratio < 1.0 / kConsistencyFactor) {
            check.consistency = Consistency::AssignmentLow;
        } else {
            check.consistency = Consistency::Consistent;
        }
    }
    return check;
}

} // namespace apppulse::application
