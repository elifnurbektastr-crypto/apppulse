#pragma once
// -----------------------------------------------------------------------------
// EscapeCheck - "Bu işi başka yolla mı yaptın?" sorusunun cevabı (Tampon 8)
// -----------------------------------------------------------------------------
// Değer nesnesi gibi davranır: Hangi deneme, ne cevap, ne zaman. Cevabın SONUCU
// (olayın dönüşmesi ya da silinmesi) usage_event'tedir; bu kayıt iz (audit) içindir
// ve aynı denemenin tekrar sorulmasını engeller.
//
// Neden kişi bilgisi yok? KVKK: Kimin cevapladığı, denemenin anonim kullanıcı
// kodundan (task_attempt.user_code) bellidir; ayrıca ad saklanmaz.

#include "domain/DateTime.h"
#include "domain/Enums.h"

#include <cstdint>

namespace apppulse::domain {

class EscapeCheck {
public:
    // attemptId > 0 olmalı (aksi hâlde DomainError).
    EscapeCheck(std::int64_t attemptId, EscapeAnswer answer, DateTime answeredAt);

    std::int64_t attemptId() const { return attemptId_; }
    EscapeAnswer answer() const { return answer_; }
    const DateTime& answeredAt() const { return answeredAt_; }

private:
    std::int64_t attemptId_;
    EscapeAnswer answer_;
    DateTime answeredAt_;
};

} // namespace apppulse::domain
