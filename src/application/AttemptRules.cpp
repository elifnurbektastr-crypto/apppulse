#include "application/AttemptRules.h"

namespace apppulse::application {

using namespace apppulse::domain;

bool isOutlier(const TaskAttempt& attempt, const Assumptions& assumptions)
{
    const std::optional<double> duration = attempt.durationMinutes();
    return duration.has_value() && *duration > assumptions.outlierMaxMinutes();
}

bool isEligibleForBaseline(const TaskAttempt& attempt, std::int64_t moduleId,
                           const std::string& taskType, const Assumptions& assumptions)
{
    // Koşulları ucuzdan pahalıya sıraladık; ilk sağlanmayan koşulda çıkılır.
    if (attempt.moduleId() != moduleId || attempt.taskType() != taskType) {
        return false;
    }
    if (attempt.outcome() != TaskOutcome::SistemdeTamamlandi || !attempt.events().empty()) {
        return false;
    }
    const std::optional<double> duration = attempt.durationMinutes();
    return duration.has_value() && *duration > 0.0 && !isOutlier(attempt, assumptions);
}

} // namespace apppulse::application
