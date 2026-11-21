#include "domain/TaskBaseline.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

TaskBaseline::TaskBaseline(std::int64_t moduleId, std::string taskType, double expectedMinutes,
                           BaselineMethod method)
    : moduleId_(moduleId)
    , taskType_(std::move(taskType))
    , expectedMinutes_(expectedMinutes)
    , method_(method)
{
    validation::requirePositiveId(moduleId_, "Modül kimliği");
    validation::requireNotBlank(taskType_, "İş türü (task_type)");
    validation::requireGreaterThan(expectedMinutes_, 0.0, "Beklenen süre");
}

} // namespace apppulse::domain
