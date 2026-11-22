#include "application/SizeBands.h"

#include "application/AttemptRules.h"
#include "application/Statistics.h"

#include <algorithm>

namespace apppulse::application {

using namespace apppulse::domain;

std::optional<int> SizeBands::bandOf(int units) const
{
    if (!active()) {
        return std::nullopt;
    }
    if (units <= *lowerEdge) {
        return 0;
    }
    return units <= *upperEdge ? 1 : 2;
}

SizeBands buildSizeBands(const std::vector<TaskAttempt>& attempts, std::int64_t moduleId,
                         const std::string& taskType, const Assumptions& assumptions)
{
    struct Sample {
        int units;
        double minutes;
    };
    std::vector<Sample> clean;
    for (const TaskAttempt& attempt : attempts) {
        if (attempt.workUnits().has_value() && isEligibleForBaseline(attempt, moduleId, taskType, assumptions)) {
            clean.push_back({*attempt.workUnits(), *attempt.durationMinutes()});
        }
    }
    SizeBands bands;
    if (clean.size() < static_cast<std::size_t>(kSizeBandCount * kMinimumBandSample)) {
        return bands;   // üç gruba yetecek temiz örnek yok: gruplama yok (eski davranış)
    }

    // Üçte birlik dilimler: büyüklüğe göre sıralı listede ilk üçte birin ve ilk üçte ikinin
    // SON değeri (dahil üst sınır). Örn. 15 değer: 5. ve 10. değer. (n/3 alınsaydı ilk grup
    // ikinci grubun ilk değerini de içine alırdı.)
    std::vector<int> units;
    units.reserve(clean.size());
    for (const Sample& s : clean) {
        units.push_back(s.units);
    }
    std::sort(units.begin(), units.end());
    bands.lowerEdge = units[units.size() / 3 - 1];
    bands.upperEdge = units[(units.size() * 2) / 3 - 1];

    std::array<std::vector<double>, kSizeBandCount> perBand;
    for (const Sample& s : clean) {
        perBand[static_cast<std::size_t>(*bands.bandOf(s.units))].push_back(s.minutes);
    }
    for (std::size_t b = 0; b < perBand.size(); ++b) {
        bands.sampleCounts[b] = static_cast<int>(perBand[b].size());
        if (bands.sampleCounts[b] >= kMinimumBandSample) {
            bands.medians[b] = median(std::move(perBand[b]));
        }
    }
    return bands;
}

std::optional<double> expectedMinutesFor(const TaskAttempt& attempt, std::optional<double> taskLevel,
                                         const SizeBands& bands)
{
    if (attempt.workUnits().has_value()) {
        if (const std::optional<int> band = bands.bandOf(*attempt.workUnits())) {
            if (const auto& bandMedian = bands.medians[static_cast<std::size_t>(*band)]) {
                return bandMedian;
            }
        }
    }
    return taskLevel;   // büyüklük yok ya da grupta yeterli örnek yok: eski davranış
}

} // namespace apppulse::application
