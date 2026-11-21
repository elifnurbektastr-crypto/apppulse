#include "domain/Module.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

Module::Module(std::int64_t applicationId, std::string name)
    : applicationId_(applicationId)
    , name_(std::move(name))
{
    validation::requirePositiveId(applicationId_, "Uygulama kimliği");
    validation::requireNotBlank(name_, "Modül adı");
}

void Module::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Modül kimliği");
    id_ = id;
}

} // namespace apppulse::domain
