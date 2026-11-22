#include "application/LossAllocation.h"

#include "domain/WorkaroundEvent.h"

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

// Terk edilen denemedeki kaçış: süresi sistem dışında geçti, ölçülen sürede yok.
bool isOutsideSystemEscape(const TaskAttempt& attempt, const UsageEvent& event)
{
    return attempt.outcome() == TaskOutcome::Terk && event.type() == EventType::Workaround;
}

} // namespace (anonim)

std::vector<LossShare> allocateLoss(const TaskAttempt& attempt, const AttemptLoss& loss,
                                    const Assumptions& assumptions)
{
    std::vector<LossShare> shares;
    if (loss.basis == LossBasis::Outlier) {
        return shares;   // aykırı deneme hiç hesaba katılmaz (olayları dahil)
    }
    const auto& events = attempt.events();

    if (loss.basis == LossBasis::Estimated) {
        // Her olay kendi tahmini kadar pay alır (şüpheli kaçış da, kendi düşük katsayısıyla).
        for (const auto& event : events) {
            const double estimate = event->estimatedLostMinutes(assumptions);
            if (estimate > 0.0) {
                shares.push_back({event->issueId(), estimate, event->source(), LossBasis::Estimated});
            }
        }
        return shares;
    }

    // Measured ya da NotSlow: Önce ölçülen kayıp, eşit bölmeye katılan olaylara.
    if (loss.basis == LossBasis::Measured && loss.lostMinutes > 0.0) {
        std::vector<const UsageEvent*> splitting;
        for (const auto& event : events) {
            if (event->source() != DataSource::SupheliKacis && !isOutsideSystemEscape(attempt, *event)) {
                splitting.push_back(event.get());
            }
        }
        if (splitting.empty()) {
            // Gözlenmiş olay yok: Kaybın nedeni bilinmiyor; ölçüm otomatik zaman damgasından.
            shares.push_back({std::nullopt, loss.lostMinutes, DataSource::Otomatik, LossBasis::Measured});
        } else {
            const double perEvent = loss.lostMinutes / static_cast<double>(splitting.size());
            for (const UsageEvent* event : splitting) {
                shares.push_back({event->issueId(), perEvent, event->source(), LossBasis::Measured});
            }
        }
    }

    // Sonra sistem dışı kaçış süresi, ÜSTÜNE (deneme yavaş olmasa da: terk edilen iş
    // sistemden erken çıktığı için ölçülen süre kısa kalır).
    for (const auto& event : events) {
        if (isOutsideSystemEscape(attempt, *event)) {
            const double minutes = event->estimatedLostMinutes(assumptions);
            if (minutes > 0.0) {
                shares.push_back({event->issueId(), minutes, event->source(), LossBasis::Estimated});
            }
        }
    }
    return shares;
}

} // namespace apppulse::application
