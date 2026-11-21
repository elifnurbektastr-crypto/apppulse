#include "application/LossCalculator.h"

#include "application/AttemptRules.h"
#include "domain/Validation.h"

namespace apppulse::application {

using namespace apppulse::domain;

AttemptLoss calculateAttemptLoss(const TaskAttempt& attempt, std::optional<double> expectedMinutes,
                                 const Assumptions& assumptions)
{
    if (expectedMinutes.has_value()) {
        validation::requireGreaterThan(*expectedMinutes, 0.0, "Beklenen süre");
    }

    // 1) Aykırı değer: hiç hesaba katılmaz (olaylarının tahmini de dahil).
    if (isOutlier(attempt, assumptions)) {
        return {0.0, LossBasis::Outlier};
    }

    // 2) Ölçüm: beklenen süre ve gerçek süre ikisi de biliniyorsa.
    const std::optional<double> duration = attempt.durationMinutes();
    if (expectedMinutes.has_value() && duration.has_value()) {
        const double threshold = *expectedMinutes * assumptions.slownessThreshold();
        if (*duration > threshold) {
            // Eşik yalnızca "yavaş mı?" kararını verir; kayıp farkın TAMAMIDIR.
            return {*duration - *expectedMinutes, LossBasis::Measured};
        }
        // Yavaş değilse olaylar olsa bile kayıp yok (Karar 8: olaylar kaybı
        // açıklar, üstüne eklenmez).
        return {0.0, LossBasis::NotSlow};
    }

    // 3) Yedek tahmin: Her olay kendi formülünü uygular (polimorfizm).
    double estimated = 0.0;
    for (const auto& event : attempt.events()) {
        estimated += event->estimatedLostMinutes(assumptions);
    }
    return {estimated, LossBasis::Estimated};
}

} // namespace apppulse::application
