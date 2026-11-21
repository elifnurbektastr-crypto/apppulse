#include "infrastructure/DatabaseError.h"

#include <sqlite3.h>

namespace apppulse::infrastructure {

DatabaseError::DatabaseError(const std::string& message, int sqliteCode)
    : std::runtime_error(message)
    , sqliteCode_(sqliteCode)
{
}

bool DatabaseError::isConstraintViolation() const noexcept
{
    // Genişletilmiş kodun alt 8 biti ana koddur:
    //   SQLITE_CONSTRAINT_UNIQUE (2067) & 0xFF == SQLITE_CONSTRAINT (19)
    return (sqliteCode_ & 0xFF) == SQLITE_CONSTRAINT;
}

} // namespace apppulse::infrastructure
