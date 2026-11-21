#include "application/Payback.h"

#include "domain/Validation.h"

#include <limits>

namespace apppulse::application {

using namespace apppulse::domain;

double Payback::sortKey() const
{
    // numeric_limits<double>::infinity(): Her sayıdan büyük; "geri ödenmez" en sona.
    return kind == PaybackKind::Never ? std::numeric_limits<double>::infinity() : months;
}

Payback calculatePayback(double solutionCostTl, double annualSavingsTl)
{
    validation::requireAtLeast(solutionCostTl, 0.0, "Çözüm maliyeti");
    validation::requireFinite(annualSavingsTl, "Yıllık tasarruf");

    if (annualSavingsTl <= 0.0) {
        return {PaybackKind::Never, 0.0};
    }
    if (solutionCostTl == 0.0) {
        return {PaybackKind::Immediate, 0.0};
    }
    const double monthlySavings = annualSavingsTl / 12.0;
    const double months = solutionCostTl / monthlySavings;
    return {months > kLongPaybackMonths ? PaybackKind::LongerThanTenYears : PaybackKind::Months, months};
}

} // namespace apppulse::application
