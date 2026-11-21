#include "domain/WorkaroundEvent.h"

#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

WorkaroundEvent::WorkaroundEvent(DateTime occurredAt, DataSource source,
                                 std::string altTool, double minutesSpent)
    : UsageEvent(std::move(occurredAt), source)
    , altTool_(std::move(altTool))
    , minutesSpent_(minutesSpent)
{
    // Şema: alt_tool NOT NULL, minutes_spent >= 0. Boş araç adını da reddediyoruz:
    // "hangi araca kaçıldı" bilgisi raporun ana çıktılarından biri.
    validation::requireNotBlank(altTool_, "Alternatif araç (alt_tool)");
    validation::requireAtLeast(minutesSpent_, 0.0, "Başka araçta geçen süre (minutes_spent)");
}

double WorkaroundEvent::estimatedLostMinutes(const Assumptions& /*assumptions*/) const
{
    return minutesSpent_;
}

} // namespace apppulse::domain
