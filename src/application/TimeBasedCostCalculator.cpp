#include "application/TimeBasedCostCalculator.h"

#include "domain/Validation.h"

namespace apppulse::application {

using namespace apppulse::domain;

double TimeBasedCostCalculator::costTl(double minutes, const Assumptions& assumptions) const
{
    validation::requireAtLeast(minutes, 0.0, "Kayıp dakika");
    return minutes / 60.0 * assumptions.hourlyCost();
}

double TimeBasedCostCalculator::weightedCostTl(double minutes, DataSource source,
                                               const Assumptions& assumptions) const
{
    return costTl(minutes, assumptions) * assumptions.confidenceWeight(source);
}

} // namespace apppulse::application
