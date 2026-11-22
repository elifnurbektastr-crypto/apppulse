#include "domain/EscapeCheck.h"

#include "domain/DomainError.h"

namespace apppulse::domain {

EscapeCheck::EscapeCheck(std::int64_t attemptId, EscapeAnswer answer, DateTime answeredAt)
    : attemptId_(attemptId)
    , answer_(answer)
    , answeredAt_(answeredAt)
{
    if (attemptId_ <= 0) {
        throw DomainError("Kaçış cevabı için deneme kimliği pozitif olmalı");
    }
}

} // namespace apppulse::domain
