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

void Module::setAnnualAttemptVolume(std::optional<double> volume)
{
    if (volume.has_value()) {
        validation::requireGreaterThan(*volume, 0.0, "Yıllık işlem sayısı");
    }
    annualAttemptVolume_ = volume;
}

void Module::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Modül kimliği");
    id_ = id;
}

} // namespace apppulse::domain
