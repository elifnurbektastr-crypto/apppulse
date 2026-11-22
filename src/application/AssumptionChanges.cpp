#include "application/AssumptionChanges.h"

#include "application/DisplayNames.h"

#include <charconv>
#include <cmath>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

// Formdaki adımlardan çok küçük farklar (kayan nokta gürültüsü) "değişiklik" sayılmasın.
constexpr double kTolerance = 1e-9;

bool differs(double a, double b)
{
    return std::abs(a - b) > kTolerance;
}

std::string change(const std::string& name, const std::string& before, const std::string& after)
{
    return name + " " + before + " → " + after;
}

std::string investmentText(const std::optional<double>& value)
{
    return value ? turkishNumber(*value, 0) + " TL" : std::string("bilinmiyor");
}

} // namespace (anonim)

std::string turkishNumber(double value, int decimals)
{
    if (!std::isfinite(value)) {
        return "—";
    }
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, decimals);
    std::string text(buffer, result.ptr);
    if (text.front() == '-' && text.find_first_not_of("-0.") == std::string::npos) {
        text.erase(text.begin());   // "-0" yanıltıcı
    }
    const bool negative = text.front() == '-';
    const std::size_t digitsStart = negative ? 1 : 0;
    const std::size_t point = text.find('.');
    std::string integer = text.substr(digitsStart, point == std::string::npos ? std::string::npos : point - digitsStart);
    const std::string fraction = point == std::string::npos ? std::string() : text.substr(point + 1);

    // Binlik ayraç: sağdan her 3 basamakta bir nokta.
    for (int i = static_cast<int>(integer.size()) - 3; i > 0; i -= 3) {
        integer.insert(static_cast<std::size_t>(i), ".");
    }
    return (negative ? "-" : "") + integer + (fraction.empty() ? "" : "," + fraction);
}

std::vector<std::string> describeAssumptionChanges(const Assumptions& before, const Assumptions& after,
                                                   std::optional<double> investmentBefore,
                                                   std::optional<double> investmentAfter)
{
    std::vector<std::string> changes;
    if (differs(before.hourlyCost(), after.hourlyCost())) {
        changes.push_back(change("saatlik maliyet", turkishNumber(before.hourlyCost(), 0),
                                 turkishNumber(after.hourlyCost(), 0) + " TL/saat"));
    }
    if (differs(before.slownessThreshold(), after.slownessThreshold())) {
        changes.push_back(change("yavaşlık eşiği", "×" + turkishNumber(before.slownessThreshold(), 2),
                                 "×" + turkishNumber(after.slownessThreshold(), 2)));
    }
    if (differs(before.confidenceDelta(), after.confidenceDelta())) {
        changes.push_back(change("güven payı", "±" + turkishNumber(before.confidenceDelta(), 2),
                                 "±" + turkishNumber(after.confidenceDelta(), 2)));
    }
    const bool investmentChanged = investmentBefore.has_value() != investmentAfter.has_value()
                                || (investmentBefore && differs(*investmentBefore, *investmentAfter));
    if (investmentChanged) {
        changes.push_back(change("yatırım", investmentText(investmentBefore), investmentText(investmentAfter)));
    }
    for (DataSource source : kAllDataSources) {
        if (differs(before.confidenceWeight(source), after.confidenceWeight(source))) {
            changes.push_back(change("güven katsayısı (" + dataSourceName(source) + ")",
                                     turkishNumber(before.confidenceWeight(source), 2),
                                     turkishNumber(after.confidenceWeight(source), 2)));
        }
    }
    return changes;
}

std::optional<std::string> describeAnnualVolumeChange(const std::string& moduleName, std::optional<double> before,
                                                      std::optional<double> after)
{
    const bool changed = before.has_value() != after.has_value() || (before && differs(*before, *after));
    if (!changed) {
        return std::nullopt;
    }
    auto text = [](const std::optional<double>& value) {
        return value ? turkishNumber(*value, 0) : std::string("bilinmiyor");
    };
    return change("yıllık işlem sayısı (" + moduleName + ")", text(before), text(after));
}

} // namespace apppulse::application
