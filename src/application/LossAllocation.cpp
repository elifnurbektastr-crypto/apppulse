#include "application/LossAllocation.h"

namespace apppulse::application {

using namespace apppulse::domain;

std::vector<LossShare> allocateLoss(const TaskAttempt& attempt, const AttemptLoss& loss,
                                    const Assumptions& assumptions)
{
    std::vector<LossShare> shares;
    if (loss.lostMinutes <= 0.0) {
        return shares;
    }

    const auto& events = attempt.events();

    if (loss.basis == LossBasis::Measured) {
        if (events.empty()) {
            // Olay yok: Kaybın nedeni bilinmiyor; ölçüm otomatik zaman damgasından.
            shares.push_back({std::nullopt, loss.lostMinutes, DataSource::Otomatik});
            return shares;
        }
        const double perEvent = loss.lostMinutes / static_cast<double>(events.size());
        for (const auto& event : events) {
            shares.push_back({event->issueId(), perEvent, event->source()});
        }
        return shares;
    }

    // Estimated: Her olay kendi tahmini kadar pay alır.
    for (const auto& event : events) {
        const double estimate = event->estimatedLostMinutes(assumptions);
        if (estimate > 0.0) {
            shares.push_back({event->issueId(), estimate, event->source()});
        }
    }
    return shares;
}

} // namespace apppulse::application
