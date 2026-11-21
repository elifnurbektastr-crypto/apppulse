#include "application/ManualBaselineCalculator.h"

namespace apppulse::application {

using namespace apppulse::domain;

ManualBaselineCalculator::ManualBaselineCalculator(const ITaskBaselineRepository& repository)
    : repository_(repository)
{
}

std::optional<double> ManualBaselineCalculator::expectedMinutes(
    std::int64_t moduleId, const std::string& taskType,
    const std::vector<TaskAttempt>& /*attempts*/, const Assumptions& /*assumptions*/) const
{
    const std::optional<TaskBaseline> stored = repository_.find(moduleId, taskType);
    if (!stored.has_value() || stored->method() != BaselineMethod::Manuel) {
        return std::nullopt;
    }
    return stored->expectedMinutes();
}

} // namespace apppulse::application
