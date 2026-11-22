#include "infrastructure/SqliteEscapeCheckRepository.h"

#include "domain/DomainError.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"
#include "infrastructure/SqliteTransaction.h"

#include <cmath>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

// Şüpheli olayı tanımlayan ortak koşul: Bu denemenin, teyitsiz (SUPHELI_KACIS) kaçış olayı.
constexpr const char* kSuspectedEventFilter =
    "id = ? AND task_attempt_id = ? AND event_type = 'WORKAROUND' AND data_source = 'SUPHELI_KACIS'";

void insertCheck(SqliteDatabase& database, const EscapeCheck& check)
{
    // PRIMARY KEY (task_attempt_id): Aynı deneme ikinci kez cevaplanırsa SQLite reddeder.
    // Anlaşılır mesaj için önce kendimiz bakıyoruz.
    SqliteStatement exists(database, "SELECT COUNT(*) FROM escape_check WHERE task_attempt_id = ?");
    exists.bind(1, check.attemptId());
    exists.step();
    if (exists.getInt64(0) > 0) {
        throw DomainError("Bu deneme zaten cevaplanmış (deneme: " + std::to_string(check.attemptId()) + ")");
    }
    SqliteStatement insert(database,
        "INSERT INTO escape_check (task_attempt_id, answer, answered_at) VALUES (?, ?, ?)");
    insert.bind(1, check.attemptId());
    insert.bind(2, toString(check.answer()));
    insert.bind(3, check.answeredAt().toString());
    insert.step();
}

void requireOneRow(const SqliteDatabase& database, std::int64_t eventId)
{
    if (database.changes() != 1) {
        throw DomainError("Olay bu denemenin şüpheli kaçışı değil (olay: " + std::to_string(eventId) + ")");
    }
}

} // namespace (anonim)

SqliteEscapeCheckRepository::SqliteEscapeCheckRepository(SqliteDatabase& database)
    : database_(database)
{
}

void SqliteEscapeCheckRepository::confirm(const EscapeCheck& check, std::int64_t suspectedEventId,
                                          const std::string& altTool, double minutesSpent)
{
    if (check.answer() != EscapeAnswer::Evet) {
        throw DomainError("confirm yalnızca 'evet' cevabı içindir");
    }
    // WorkaroundEvent kurucusunun kuralları (araç boş olamaz, süre >= 0) burada da geçerli:
    // olay nesne kurulmadan doğrudan güncellendiği için kural ayrıca denetlenir.
    if (altTool.empty() || !std::isfinite(minutesSpent) || minutesSpent < 0.0) {
        throw DomainError("Teyit için araç adı ve sıfırdan küçük olmayan süre gerekli");
    }
    SqliteTransaction tx(database_);
    insertCheck(database_, check);
    {
        SqliteStatement update(database_,
            std::string("UPDATE usage_event SET data_source = 'CALISAN_BILDIRIMI', alt_tool = ?, minutes_spent = ? "
                        "WHERE ") + kSuspectedEventFilter);
        update.bind(1, altTool);
        update.bind(2, minutesSpent);
        update.bind(3, suspectedEventId);
        update.bind(4, check.attemptId());
        update.step();
        requireOneRow(database_, suspectedEventId);   // fırlarsa tx yıkıcısı ROLLBACK yapar
    }
    tx.commit();
}

void SqliteEscapeCheckRepository::deny(const EscapeCheck& check, std::int64_t suspectedEventId)
{
    if (check.answer() != EscapeAnswer::Hayir) {
        throw DomainError("deny yalnızca 'hayır' cevabı içindir");
    }
    SqliteTransaction tx(database_);
    insertCheck(database_, check);
    {
        SqliteStatement remove(database_, std::string("DELETE FROM usage_event WHERE ") + kSuspectedEventFilter);
        remove.bind(1, suspectedEventId);
        remove.bind(2, check.attemptId());
        remove.step();
        requireOneRow(database_, suspectedEventId);
    }
    tx.commit();
}

std::vector<EscapeCheck> SqliteEscapeCheckRepository::findByModule(std::int64_t moduleId) const
{
    SqliteStatement select(database_,
        "SELECT c.task_attempt_id, c.answer, c.answered_at FROM escape_check c "
        "JOIN task_attempt ta ON ta.id = c.task_attempt_id WHERE ta.module_id = ? "
        "ORDER BY c.answered_at, c.task_attempt_id");
    select.bind(1, moduleId);
    std::vector<EscapeCheck> checks;
    while (select.step()) {
        checks.emplace_back(select.getInt64(0), parseEscapeAnswer(select.getText(1)),
                            DateTime::parse(select.getText(2)));
    }
    return checks;
}

} // namespace apppulse::infrastructure
