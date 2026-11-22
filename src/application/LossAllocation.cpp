#include "application/LossAllocation.h"

#include "domain/WorkaroundEvent.h"

#include <algorithm>
#include <iterator>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

// Terk edilen denemedeki kaçış: süresi sistem dışında geçti, ölçülen sürede yok.
bool isOutsideSystemEscape(const TaskAttempt& attempt, const UsageEvent& event)
{
    return attempt.outcome() == TaskOutcome::Terk && event.type() == EventType::Workaround;
}

// Bir sorun ve o sorunun bölmeye katılan olayları.
struct IssueGroup {
    IssueKey key;
    std::vector<const UsageEvent*> events;
};

std::vector<IssueGroup> groupSplittingEvents(const TaskAttempt& attempt)
{
    std::vector<IssueGroup> groups;
    for (const auto& event : attempt.events()) {
        if (!joinsMeasuredSplit(attempt, *event)) {
            continue;
        }
        auto found = std::find_if(groups.begin(), groups.end(),
                                  [&](const IssueGroup& g) { return g.key == event->issueId(); });
        if (found == groups.end()) {
            groups.push_back({event->issueId(), {}});
            found = std::prev(groups.end());
        }
        found->events.push_back(event.get());
    }
    return groups;
}

// Ölçülen kaybı sorunlara paylaştırır (karar 1, 4, 5). Pay listesine ekler.
void splitMeasuredLoss(const std::vector<IssueGroup>& groups, double lostMinutes,
                       const IssueEffects& effects, std::vector<LossShare>& shares)
{
    // Her sorunun payı (dk) ve eşit bölmeye düşülüp düşülmediği.
    std::vector<double> groupMinutes(groups.size(), lostMinutes / static_cast<double>(groups.size()));
    bool unseparated = false;

    if (groups.size() > 1) {
        std::vector<double> weights;
        for (const IssueGroup& group : groups) {
            const auto effect = effects.knownEffect(group.key);
            if (!effect.has_value()) {
                break;
            }
            weights.push_back(*effect);
        }
        if (weights.size() == groups.size()) {
            double sum = 0.0;
            for (double w : weights) {
                sum += w;
            }
            if (sum <= 0.0) {
                // Birlikte görülen sorunların hiçbiri tek başına kayıp yaratmıyor: Bu kaybı
                // açıklayan bilinen bir sorun yok (temkinli kural, Bölüm 5).
                shares.push_back({std::nullopt, lostMinutes, DataSource::Otomatik, LossBasis::Measured});
                return;
            }
            for (std::size_t i = 0; i < groups.size(); ++i) {
                groupMinutes[i] = lostMinutes * weights[i] / sum;
            }
        } else {
            unseparated = true;   // en az bir etki bilinmiyor: eşit bölme (karar 4)
        }
    }

    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (groupMinutes[i] <= 0.0) {
            continue;   // etkisi 0 olan sorun pay almaz
        }
        // Karar 5: Sorunun payı kendi olaylarına eşit bölünür (kaynak/güven olaydan gelir).
        const double perEvent = groupMinutes[i] / static_cast<double>(groups[i].events.size());
        for (const UsageEvent* event : groups[i].events) {
            shares.push_back({groups[i].key, perEvent, event->source(), LossBasis::Measured, unseparated});
        }
    }
}

} // namespace (anonim)

std::vector<LossShare> allocateLoss(const TaskAttempt& attempt, const AttemptLoss& loss,
                                    const Assumptions& assumptions, const IssueEffects& effects)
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

    // Measured ya da NotSlow: Önce ölçülen kayıp, bölmeye katılan olayların sorunlarına.
    if (loss.basis == LossBasis::Measured && loss.lostMinutes > 0.0) {
        const std::vector<IssueGroup> groups = groupSplittingEvents(attempt);
        if (groups.empty()) {
            // Gözlenmiş olay yok: Kaybın nedeni bilinmiyor; ölçüm otomatik zaman damgasından.
            shares.push_back({std::nullopt, loss.lostMinutes, DataSource::Otomatik, LossBasis::Measured});
        } else {
            splitMeasuredLoss(groups, loss.lostMinutes, effects, shares);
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
