#include "infrastructure/SqliteTaskBaselineRepository.h"

#include "infrastructure/SqliteQueryHelpers.h"

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

const char* const kSelectBaseline =
    "SELECT module_id, task_type, expected_minutes, method FROM task_baseline";

TaskBaseline readBaseline(const SqliteStatement& row)
{
    return TaskBaseline(row.getInt64(0), row.getText(1), row.getDouble(2),
                        parseBaselineMethod(row.getText(3)));
}

} // namespace (anonim)

SqliteTaskBaselineRepository::SqliteTaskBaselineRepository(SqliteDatabase& database)
    : database_(database)
{
}

std::optional<TaskBaseline> SqliteTaskBaselineRepository::find(std::int64_t moduleId,
                                                               const std::string& taskType) const
{
    // İki parametreli sorgu; ortak yardımcılar tek parametre aldığı için elle yazıyoruz.
    SqliteStatement select(database_,
        std::string(kSelectBaseline) + " WHERE module_id = ? AND task_type = ?");
    select.bind(1, moduleId);
    select.bind(2, taskType);
    if (!select.step()) {
        return std::nullopt;
    }
    return readBaseline(select);
}

std::vector<TaskBaseline> SqliteTaskBaselineRepository::findByModule(std::int64_t moduleId) const
{
    return detail::queryList<TaskBaseline>(database_,
        std::string(kSelectBaseline) + " WHERE module_id = ? ORDER BY task_type",
        moduleId, readBaseline);
}

void SqliteTaskBaselineRepository::save(const TaskBaseline& baseline)
{
    SqliteStatement upsert(database_,
        "INSERT INTO task_baseline (module_id, task_type, expected_minutes, method) VALUES (?, ?, ?, ?) "
        "ON CONFLICT (module_id, task_type) DO UPDATE SET"
        "  expected_minutes = excluded.expected_minutes,"
        "  method = excluded.method");
    upsert.bind(1, baseline.moduleId());
    upsert.bind(2, baseline.taskType());
    upsert.bind(3, baseline.expectedMinutes());
    upsert.bind(4, toString(baseline.method()));
    upsert.step();
}

void SqliteTaskBaselineRepository::remove(std::int64_t moduleId, const std::string& taskType)
{
    SqliteStatement statement(database_, "DELETE FROM task_baseline WHERE module_id = ? AND task_type = ?");
    statement.bind(1, moduleId);
    statement.bind(2, taskType);
    statement.step();
}

} // namespace apppulse::infrastructure
