#include "infrastructure/SqliteInterventionRepository.h"

#include "domain/DomainError.h"
#include "infrastructure/SqliteQueryHelpers.h"

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

Intervention readIntervention(const SqliteStatement& row)
{
    Intervention intervention(row.getInt64(1), DateTime::parse(row.getText(2)), row.getOptionalText(3));
    intervention.setId(row.getInt64(0));
    return intervention;
}

} // namespace (anonim)

SqliteInterventionRepository::SqliteInterventionRepository(SqliteDatabase& database)
    : database_(database)
{
}

void SqliteInterventionRepository::save(Intervention& intervention)
{
    if (intervention.id().has_value()) {
        throw DomainError("İyileştirme kaydı zaten kaydedilmiş; kayıtlar sonradan değiştirilmez");
    }
    SqliteStatement insert(database_, "INSERT INTO intervention (issue_id, applied_at, note) VALUES (?, ?, ?)");
    insert.bind(1, intervention.issueId());
    insert.bind(2, intervention.appliedAt().toString());
    insert.bind(3, intervention.note());
    insert.step();
    intervention.setId(database_.lastInsertRowId());
}

std::vector<Intervention> SqliteInterventionRepository::findByIssue(std::int64_t issueId) const
{
    return detail::queryList<Intervention>(database_,
        "SELECT id, issue_id, applied_at, note FROM intervention WHERE issue_id = ? ORDER BY applied_at, id",
        issueId, readIntervention);
}

std::vector<Intervention> SqliteInterventionRepository::findByModule(std::int64_t moduleId) const
{
    return detail::queryList<Intervention>(database_,
        "SELECT v.id, v.issue_id, v.applied_at, v.note FROM intervention v "
        "JOIN issue i ON i.id = v.issue_id WHERE i.module_id = ? ORDER BY v.applied_at, v.id",
        moduleId, readIntervention);
}

} // namespace apppulse::infrastructure
