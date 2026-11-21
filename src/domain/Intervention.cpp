#include "domain/Intervention.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

Intervention::Intervention(std::int64_t issueId, DateTime appliedAt, std::optional<std::string> note)
    : issueId_(issueId)
    , appliedAt_(std::move(appliedAt))
    , note_(std::move(note))
{
    validation::requirePositiveId(issueId_, "Sorun kimliği");
}

void Intervention::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "İyileştirme kimliği");
    id_ = id;
}

} // namespace apppulse::domain
