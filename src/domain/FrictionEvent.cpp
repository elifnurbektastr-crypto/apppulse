#include "domain/FrictionEvent.h"

#include "domain/Assumptions.h"   // Burada tam tanım gerekli: minutesPerRetry() çağırıyoruz.
#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

FrictionEvent::FrictionEvent(DateTime occurredAt, DataSource source, FrictionKind kind,
                             std::optional<int> severity, std::optional<int> retryCount)
    // Önce taban sınıfın kurucusu çalışır (ortak alanlar), sonra bizim alanlarımız.
    : UsageEvent(std::move(occurredAt), source)
    , kind_(kind)
    , severity_(severity)
    , retryCount_(retryCount)
{
    // Şemadaki kurallar: severity BETWEEN 1 AND 3, retry_count >= 0
    if (severity_.has_value()) {
        validation::requireBetween(*severity_, 1, 3, "Şiddet (severity)");
    }
    if (retryCount_.has_value()) {
        validation::requireAtLeast(*retryCount_, 0, "Tekrar sayısı (retry_count)");
    }
}

double FrictionEvent::estimatedLostMinutes(const Assumptions& assumptions) const
{
    // value_or(0): optional doluysa değeri, boşsa 0 döndürür.
    return retryCount_.value_or(0) * assumptions.minutesPerRetry();
}

} // namespace apppulse::domain
