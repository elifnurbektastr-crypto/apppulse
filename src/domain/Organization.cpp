#include "domain/Organization.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

Organization::Organization(std::string name)
    : name_(std::move(name))
{
    validation::requireNotBlank(name_, "Kurum adı");
}

void Organization::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Kurum kimliği");
    id_ = id;
}

} // namespace apppulse::domain
