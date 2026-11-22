#include "application/IssueEffects.h"

#include <algorithm>

namespace apppulse::application {

using namespace apppulse::domain;

bool joinsMeasuredSplit(const TaskAttempt& attempt, const UsageEvent& event)
{
    if (event.source() == DataSource::SupheliKacis) {
        return false;
    }
    const bool outsideSystemEscape =
        attempt.outcome() == TaskOutcome::Terk && event.type() == EventType::Workaround;
    return !outsideSystemEscape;
}

std::vector<IssueKey> splittingIssueKeys(const TaskAttempt& attempt)
{
    std::vector<IssueKey> keys;
    for (const auto& event : attempt.events()) {
        if (joinsMeasuredSplit(attempt, *event)
            && std::find(keys.begin(), keys.end(), event->issueId()) == keys.end()) {
            keys.push_back(event->issueId());
        }
    }
    return keys;
}

void IssueEffects::addSoloAttempt(const IssueKey& key, double lostMinutes)
{
    IssueEffect& effect = effects_[key];
    ++effect.soloAttempts;
    effect.totalLostMinutes += lostMinutes;
}

std::optional<double> IssueEffects::knownEffect(const IssueKey& key) const
{
    const auto found = effects_.find(key);
    if (found == effects_.end() || found->second.soloAttempts < kMinimumSoloAttempts) {
        return std::nullopt;
    }
    return found->second.meanLostMinutes();
}

IssueEffects estimateIssueEffects(const std::vector<MeasuredAttempt>& attempts)
{
    IssueEffects effects;
    for (const MeasuredAttempt& measured : attempts) {
        const LossBasis basis = measured.loss.basis;
        if (basis != LossBasis::Measured && basis != LossBasis::NotSlow) {
            continue;
        }
        const std::vector<IssueKey> keys = splittingIssueKeys(*measured.attempt);
        if (keys.size() == 1) {
            // Yavaş değilse kayıp 0 olarak girer (calculateAttemptLoss NotSlow'da 0 verir).
            const double lost = basis == LossBasis::Measured ? measured.loss.lostMinutes : 0.0;
            effects.addSoloAttempt(keys.front(), lost);
        }
    }
    return effects;
}

} // namespace apppulse::application
