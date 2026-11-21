#include "application/MedianBaselineCalculator.h"

#include "application/AttemptRules.h"
#include "application/Statistics.h"
#include "domain/DomainError.h"

#include <utility>

namespace apppulse::application {

using namespace apppulse::domain;

MedianBaselineCalculator::MedianBaselineCalculator(std::size_t minimumSampleSize)
    : minimumSampleSize_(minimumSampleSize)
{
    if (minimumSampleSize_ == 0) {
        throw DomainError("Medyan için en az örnek sayısı 1 veya daha fazla olmalı");
    }
}

std::optional<double> MedianBaselineCalculator::expectedMinutes(
    std::int64_t moduleId, const std::string& taskType,
    const std::vector<TaskAttempt>& attempts, const Assumptions& assumptions) const
{
    std::vector<double> durations;
    for (const TaskAttempt& attempt : attempts) {
        if (isEligibleForBaseline(attempt, moduleId, taskType, assumptions)) {
            durations.push_back(*attempt.durationMinutes());   // uygunsa süre kesin var
        }
    }

    if (durations.size() < minimumSampleSize_) {
        return std::nullopt;   // yeterli örnek yok -> baseline yok
    }
    // std::move: durations'a artık ihtiyacımız yok; median kopyalamadan devralsın.
    return median(std::move(durations));
}

} // namespace apppulse::application
