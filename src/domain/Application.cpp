#include "domain/Application.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

Application::Application(std::int64_t organizationId, std::string name,
                         std::optional<double> investmentCost)
    : organizationId_(organizationId)
    , name_(std::move(name))
{
    validation::requirePositiveId(organizationId_, "Kurum kimliği");
    validation::requireNotBlank(name_, "Uygulama adı");
    setInvestmentCost(investmentCost);   // kural tek yerde: setter
}

void Application::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Uygulama kimliği");
    id_ = id;
}

void Application::setInvestmentCost(std::optional<double> cost)
{
    if (cost.has_value()) {
        validation::requireAtLeast(*cost, 0.0, "Yatırım tutarı");
    }
    investmentCost_ = cost;
}

} // namespace apppulse::domain
