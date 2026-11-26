#include "infrastructure/DataCatalog.h"

#include "infrastructure/SqliteStatement.h"

namespace apppulse::infrastructure {

std::vector<DataSourceInfo> listDataSources(SqliteDatabase& database)
{
    SqliteStatement query(database,
        "SELECT o.id, o.name, o.simulated, a.id, a.name, MIN(t.started_at), MAX(t.started_at), COUNT(t.id) "
        "FROM organization o "
        "JOIN application a ON a.organization_id = o.id "
        "LEFT JOIN module m ON m.application_id = a.id "
        "LEFT JOIN task_attempt t ON t.module_id = m.id "
        "WHERE a.id = (SELECT MIN(id) FROM application WHERE organization_id = o.id) "
        "GROUP BY o.id, a.id ORDER BY o.id");
    std::vector<DataSourceInfo> sources;
    while (query.step()) {
        DataSourceInfo info;
        info.organizationId = query.getInt64(0);
        info.organizationName = query.getText(1);
        info.simulated = query.getInt64(2) != 0;
        info.applicationId = query.getInt64(3);
        info.applicationName = query.getText(4);
        info.attemptCount = query.getInt64(7);
        if (info.attemptCount > 0) {
            info.firstAttempt = domain::DateTime::parse(query.getText(5));
            info.lastAttempt = domain::DateTime::parse(query.getText(6));
        }
        sources.push_back(std::move(info));
    }
    return sources;
}

} // namespace apppulse::infrastructure
