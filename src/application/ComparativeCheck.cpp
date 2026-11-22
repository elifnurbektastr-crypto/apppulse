#include "application/ComparativeCheck.h"

#include "application/AttemptRules.h"
#include "application/Statistics.h"

#include <algorithm>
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

ComparativeCheck compareIssueLoss(const std::vector<const TaskAttempt*>& periodAttempts, std::int64_t issueId,
                                  double assignedMeasuredMinutes, const Assumptions& assumptions)
{
    // 1) Sorunun hatasının görüldüğü iş türleri (std::map: iş türü adına göre sıralı).
    std::map<std::string, std::vector<double>> errorDurations;
    for (const TaskAttempt* attempt : periodAttempts) {
        if (isErrorSample(*attempt, issueId, assumptions)) {
            errorDurations[attempt->taskType()].push_back(*attempt->durationMinutes());
        }
    }

    ComparativeCheck check;
    check.assignedMinutes = assignedMeasuredMinutes;
    bool anySufficient = false;
    for (auto& [taskType, errors] : errorDurations) {
        // 2) Aynı iş türünün temiz denemeleri (beklenen süre için kullanılan tanımın aynısı).
        std::vector<double> clean;
        for (const TaskAttempt* attempt : periodAttempts) {
            if (isEligibleForBaseline(*attempt, attempt->moduleId(), taskType, assumptions)) {
                clean.push_back(*attempt->durationMinutes());
            }
        }
        ComparisonPart part;
        part.taskType = taskType;
        part.cleanCount = static_cast<int>(clean.size());
        part.errorCount = static_cast<int>(errors.size());
        part.cleanMedian = median(std::move(clean));
        part.errorMedian = median(std::move(errors));   // sayı yukarıda alındı; liste artık gerekmiyor
        part.sufficient = part.cleanCount >= kMinimumComparisonGroup && part.errorCount >= kMinimumComparisonGroup;
        if (part.sufficient) {
            anySufficient = true;
            check.comparativeMinutes += (*part.errorMedian - *part.cleanMedian) * part.errorCount;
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
