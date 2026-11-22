#include "domain/TaskAttempt.h"

#include "domain/DomainError.h"
#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

TaskAttempt::TaskAttempt(std::int64_t moduleId, std::string taskType, std::string userCode,
                         DateTime startedAt, std::optional<DateTime> endedAt, TaskOutcome outcome)
    : moduleId_(moduleId)
    , taskType_(std::move(taskType))
    , userCode_(std::move(userCode))
    , startedAt_(std::move(startedAt))
    , endedAt_(std::move(endedAt))
    , outcome_(outcome)
{
    validation::requirePositiveId(moduleId_, "Modül kimliği");
    validation::requireNotBlank(taskType_, "İş türü (task_type)");
    validation::requireNotBlank(userCode_, "Kullanıcı kodu (user_code)");

    if (endedAt_.has_value() && *endedAt_ < startedAt_) {
        throw DomainError("Deneme bitişi başlangıçtan önce olamaz: "
                          + startedAt_.toString() + " -> " + endedAt_->toString());
    }
}

void TaskAttempt::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Deneme kimliği");
    id_ = id;
}

void TaskAttempt::setWorkUnits(std::optional<int> units)
{
    if (units.has_value() && *units <= 0) {
        throw DomainError("İş büyüklüğü 0'dan büyük olmalı (ör. kalem sayısı)");
    }
    workUnits_ = units;
}

std::optional<double> TaskAttempt::durationMinutes() const
{
    if (!endedAt_.has_value()) {
        return std::nullopt;   // "değer yok"
    }
    return startedAt_.minutesUntil(*endedAt_);
}

void TaskAttempt::addEvent(std::unique_ptr<UsageEvent> event)
{
    if (!event) {
        throw DomainError("Denemeye boş olay eklenemez");
    }
    // push_back(std::move(...)): unique_ptr kopyalanamaz, yalnızca taşınabilir.
    // Taşıma sonrası 'event' boşalır; sahiplik artık vektördedir.
    events_.push_back(std::move(event));
}

} // namespace apppulse::domain
