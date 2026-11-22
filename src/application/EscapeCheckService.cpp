#include "application/EscapeCheckService.h"

#include "application/Statistics.h"
#include "domain/EscapeCheck.h"
#include "domain/WorkaroundEvent.h"

#include <algorithm>
#include <map>
#include <set>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

bool hasEventOfType(const TaskAttempt& attempt, EventType type)
{
    return std::any_of(attempt.events().begin(), attempt.events().end(),
                       [type](const auto& event) { return event->type() == type; });
}

const UsageEvent* suspectedEventOf(const TaskAttempt& attempt)
{
    for (const auto& event : attempt.events()) {
        if (event->type() == EventType::Workaround && event->source() == DataSource::SupheliKacis) {
            return event.get();
        }
    }
    return nullptr;
}

std::optional<std::int64_t> frictionIssueOf(const TaskAttempt& attempt)
{
    for (const auto& event : attempt.events()) {
        if (event->type() == EventType::Friction && event->issueId().has_value()) {
            return event->issueId();
        }
    }
    return std::nullopt;
}

std::set<std::int64_t> answeredAttempts(const IEscapeCheckRepository& checks, std::int64_t moduleId)
{
    std::set<std::int64_t> answered;
    for (const EscapeCheck& check : checks.findByModule(moduleId)) {
        answered.insert(check.attemptId());
    }
    return answered;
}

} // namespace (anonim)

std::optional<SuspicionReason> suspicionReason(const TaskAttempt& attempt, std::optional<double> expectedMinutes,
                                               double durationFactor)
{
    // Kaçış zaten kayıtlıysa (teyitli ya da şüpheli) sorulacak bir şey yok.
    if (!hasEventOfType(attempt, EventType::Friction) || hasEventOfType(attempt, EventType::Workaround)) {
        return std::nullopt;
    }
    if (attempt.outcome() == TaskOutcome::Terk) {
        return SuspicionReason::Abandoned;
    }
    const std::optional<double> duration = attempt.durationMinutes();
    if (expectedMinutes.has_value() && duration.has_value() && *duration > durationFactor * *expectedMinutes) {
        return SuspicionReason::TooLong;
    }
    return std::nullopt;
}

double estimatedEscapeMinutes(const std::string& taskType, const std::vector<TaskAttempt>& attempts)
{
    std::vector<double> confirmed;
    for (const TaskAttempt& attempt : attempts) {
        if (attempt.taskType() != taskType) {
            continue;
        }
        for (const auto& event : attempt.events()) {
            const bool trusted = event->source() == DataSource::CalisanBildirimi
                              || event->source() == DataSource::Dogrulanmis;
            if (event->type() == EventType::Workaround && trusted) {
                confirmed.push_back(static_cast<const WorkaroundEvent&>(*event).minutesSpent());
            }
        }
    }
    return median(std::move(confirmed)).value_or(kDefaultEscapeMinutes);
}

EscapeCheckService::EscapeCheckService(ITaskAttemptRepository& attempts, const IBaselineCalculator& baseline,
                                       IEscapeCheckRepository& checks)
    : attempts_(attempts)
    , baseline_(baseline)
    , checks_(checks)
{
}

int EscapeCheckService::detect(std::int64_t moduleId, const Assumptions& assumptions)
{
    const std::vector<TaskAttempt> all = attempts_.findByModule(moduleId);
    const std::set<std::int64_t> answered = answeredAttempts(checks_, moduleId);

    // Beklenen süre ve kaçış süresi iş türü başına BİR KEZ.
    std::map<std::string, std::optional<double>> expectedByType;
    std::map<std::string, double> escapeMinutesByType;
    int added = 0;
    for (const TaskAttempt& attempt : all) {
        // "Hayır" denmiş denemenin şüpheli olayı silinmiştir; cevap kaydı yeniden sorulmasını engeller.
        if (!attempt.id().has_value() || answered.count(*attempt.id()) > 0) {
            continue;
        }
        const std::string& type = attempt.taskType();
        if (expectedByType.count(type) == 0) {
            expectedByType[type] = baseline_.expectedMinutes(moduleId, type, all, assumptions);
            escapeMinutesByType[type] = estimatedEscapeMinutes(type, all);
        }
        if (!suspicionReason(attempt, expectedByType[type]).has_value()) {
            continue;
        }
        WorkaroundEvent suspected(attempt.endedAt().value_or(attempt.startedAt()), DataSource::SupheliKacis,
                                  kUnknownTool, escapeMinutesByType[type]);
        suspected.setIssueId(frictionIssueOf(attempt));
        attempts_.addEvent(*attempt.id(), suspected);
        ++added;
    }
    return added;
}

std::vector<SuspectedEscape> EscapeCheckService::pending(std::int64_t moduleId, const Assumptions& assumptions) const
{
    const std::vector<TaskAttempt> all = attempts_.findByModule(moduleId);
    const std::set<std::int64_t> answered = answeredAttempts(checks_, moduleId);
    std::map<std::string, std::optional<double>> expectedByType;

    std::vector<SuspectedEscape> result;
    for (const TaskAttempt& attempt : all) {
        const UsageEvent* suspected = suspectedEventOf(attempt);
        if (suspected == nullptr || !attempt.id().has_value() || answered.count(*attempt.id()) > 0) {
            continue;
        }
        const std::string& type = attempt.taskType();
        if (expectedByType.count(type) == 0) {
            expectedByType[type] = baseline_.expectedMinutes(moduleId, type, all, assumptions);
        }
        SuspectedEscape item;
        item.attemptId = *attempt.id();
        item.suspectedEventId = suspected->id().value_or(0);
        item.taskType = type;
        item.userCode = attempt.userCode();
        item.startedAt = attempt.startedAt();
        item.durationMinutes = attempt.durationMinutes();
        item.expectedMinutes = expectedByType[type];
        item.reason = attempt.outcome() == TaskOutcome::Terk ? SuspicionReason::Abandoned : SuspicionReason::TooLong;
        item.issueId = suspected->issueId();
        item.estimatedMinutes = static_cast<const WorkaroundEvent&>(*suspected).minutesSpent();
        result.push_back(item);
    }
    return result;   // findByModule zaten başlangıç zamanına göre sıralı
}

void EscapeCheckService::confirm(std::int64_t attemptId, std::int64_t suspectedEventId, const std::string& altTool,
                                 double minutesSpent, const DateTime& answeredAt)
{
    checks_.confirm(EscapeCheck(attemptId, EscapeAnswer::Evet, answeredAt), suspectedEventId, altTool, minutesSpent);
}

void EscapeCheckService::deny(std::int64_t attemptId, std::int64_t suspectedEventId, const DateTime& answeredAt)
{
    checks_.deny(EscapeCheck(attemptId, EscapeAnswer::Hayir, answeredAt), suspectedEventId);
}

} // namespace apppulse::application
