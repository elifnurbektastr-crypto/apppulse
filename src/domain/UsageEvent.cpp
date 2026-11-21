#include "domain/UsageEvent.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

UsageEvent::UsageEvent(DateTime occurredAt, DataSource source)
    // std::move: occurredAt parametresi zaten bir kopya; onu alana "taşıyoruz",
    // ikinci kez kopyalamıyoruz. DateTime için fark küçük, ama string gibi
    // büyük nesnelerde önemli bir alışkanlık (bkz. WorkaroundEvent).
    : occurredAt_(std::move(occurredAt))
    , source_(source)
{
}

void UsageEvent::setIssueId(std::optional<std::int64_t> issueId)
{
    // has_value(): optional dolu mu? Boşsa "sorundan ayır" demektir, geçerlidir.
    if (issueId.has_value()) {
        validation::requirePositiveId(*issueId, "Sorun kimliği (issue_id)");
    }
    issueId_ = issueId;
}

void UsageEvent::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Olay kimliği");
    id_ = id;
}

} // namespace apppulse::domain
