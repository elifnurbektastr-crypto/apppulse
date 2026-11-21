#include "infrastructure/SqliteIssueRepository.h"

#include "infrastructure/SqliteQueryHelpers.h"

namespace apppulse::infrastructure {

using namespace apppulse::domain;
using detail::queryList;
using detail::queryOne;
using detail::requireUpdated;

namespace {

const char* const kSelectIssue =
    "SELECT id, module_id, title, category, root_cause, solution_cost,"
    "       remediable_ratio, remediable_ratio_low, remediable_ratio_high, status "
    "FROM issue";

Issue readIssue(const SqliteStatement& row)
{
    Issue issue(row.getInt64(1), row.getText(2), row.getText(3), parseRootCause(row.getText(4)));
    // Setter'lar üzerinden yüklüyoruz: Domain kuralları (oran sırası vb.)
    // veritabanından gelen veriye de uygulanır.
    issue.setSolutionCost(row.getDouble(5));
    issue.setRemediableRatios(row.getDouble(7), row.getDouble(6), row.getDouble(8));   // low, beklenen, high
    issue.setStatus(parseIssueStatus(row.getText(9)));
    issue.setId(row.getInt64(0));
    return issue;
}

// INSERT ve UPDATE aynı 9 değeri aynı sırayla bağlar; tek yerde tutuyoruz.
void bindIssueFields(SqliteStatement& statement, const Issue& issue)
{
    statement.bind(1, issue.moduleId());
    statement.bind(2, issue.title());
    statement.bind(3, issue.category());
    statement.bind(4, toString(issue.rootCause()));
    statement.bind(5, issue.solutionCost());
    statement.bind(6, issue.remediableRatio());
    statement.bind(7, issue.remediableRatioLow());
    statement.bind(8, issue.remediableRatioHigh());
    statement.bind(9, toString(issue.status()));
}

} // namespace (anonim)

SqliteIssueRepository::SqliteIssueRepository(SqliteDatabase& database)
    : database_(database)
{
}

void SqliteIssueRepository::save(Issue& issue)
{
    if (!issue.id().has_value()) {
        SqliteStatement insert(database_,
            "INSERT INTO issue (module_id, title, category, root_cause, solution_cost,"
            "                   remediable_ratio, remediable_ratio_low, remediable_ratio_high, status) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
        bindIssueFields(insert, issue);
        insert.step();
        issue.setId(database_.lastInsertRowId());
        return;
    }
    SqliteStatement update(database_,
        "UPDATE issue SET module_id = ?, title = ?, category = ?, root_cause = ?, solution_cost = ?,"
        "                 remediable_ratio = ?, remediable_ratio_low = ?, remediable_ratio_high = ?,"
        "                 status = ? "
        "WHERE id = ?");
    bindIssueFields(update, issue);
    update.bind(10, *issue.id());
    update.step();
    requireUpdated(database_, "Sorun", *issue.id());
}

std::optional<Issue> SqliteIssueRepository::findById(std::int64_t id) const
{
    return queryOne<Issue>(database_, std::string(kSelectIssue) + " WHERE id = ?", id, readIssue);
}

std::vector<Issue> SqliteIssueRepository::findByModule(std::int64_t moduleId) const
{
    return queryList<Issue>(database_, std::string(kSelectIssue) + " WHERE module_id = ? ORDER BY id",
                            moduleId, readIssue);
}

} // namespace apppulse::infrastructure
