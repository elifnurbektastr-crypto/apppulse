#pragma once
// -----------------------------------------------------------------------------
// SqliteEscapeCheckRepository - IEscapeCheckRepository'nin SQLite uygulaması (Tampon 8)
// -----------------------------------------------------------------------------
// confirm / deny ikişer yazma yapar (escape_check + usage_event) ve bunları TEK
// transaction'da yapar (SqliteTransaction, RAII: commit edilmezse geri alınır).
//
// Güvenlik denetimi: UPDATE/DELETE yalnızca "bu denemenin, SUPHELI_KACIS kaynaklı
// WORKAROUND olayı" için çalışır (WHERE koşulunda). Etkilenen satır 1 değilse yanlış
// olay verilmiştir: DomainError ve geri alma. Böylece panelden yanlış bir id gelse
// bile ölçülmüş bir sürtünme olayı silinemez.

#include "domain/IEscapeCheckRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteEscapeCheckRepository final : public domain::IEscapeCheckRepository {
public:
    explicit SqliteEscapeCheckRepository(SqliteDatabase& database);

    void confirm(const domain::EscapeCheck& check, std::int64_t suspectedEventId, const std::string& altTool,
                 double minutesSpent) override;
    void deny(const domain::EscapeCheck& check, std::int64_t suspectedEventId) override;
    std::vector<domain::EscapeCheck> findByModule(std::int64_t moduleId) const override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
