#include "application/NetBenefitStrategy.h"

#include "domain/Validation.h"

namespace apppulse::application {

using namespace apppulse::domain;

double expectedAnnualSavingsTl(const Issue& issue, double annualizedWeightedLossTl)
{
    validation::requireAtLeast(annualizedWeightedLossTl, 0.0, "Yıllık kayıp");
    return annualizedWeightedLossTl * issue.remediableRatio();
}

double NetBenefitStrategy::score(const Issue& issue, double annualizedWeightedLossTl) const
{
    return expectedAnnualSavingsTl(issue, annualizedWeightedLossTl) - issue.solutionCost();
}

} // namespace apppulse::application
