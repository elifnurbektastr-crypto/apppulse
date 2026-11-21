#include "application/FallbackBaselineCalculator.h"

namespace apppulse::application {

using namespace apppulse::domain;

FallbackBaselineCalculator::FallbackBaselineCalculator(const IBaselineCalculator& primary,
                                                       const IBaselineCalculator& fallback)
    : primary_(primary)
    , fallback_(fallback)
{
}

std::optional<double> FallbackBaselineCalculator::expectedMinutes(
    std::int64_t moduleId, const std::string& taskType,
    const std::vector<TaskAttempt>& attempts, const Assumptions& assumptions) const
{
    if (auto value = primary_.expectedMinutes(moduleId, taskType, attempts, assumptions)) {
        return value;
    }
    return fallback_.expectedMinutes(moduleId, taskType, attempts, assumptions);
}

} // namespace apppulse::application
