#pragma once
// -----------------------------------------------------------------------------
// SqliteTaskBaselineRepository - ITaskBaselineRepository'nin SQLite uygulaması
// -----------------------------------------------------------------------------

#include "domain/ITaskBaselineRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteTaskBaselineRepository final : public domain::ITaskBaselineRepository {
public:
    explicit SqliteTaskBaselineRepository(SqliteDatabase& database);

    std::optional<domain::TaskBaseline> find(std::int64_t moduleId, const std::string& taskType) const override;
    std::vector<domain::TaskBaseline> findByModule(std::int64_t moduleId) const override;
    void save(const domain::TaskBaseline& baseline) override;
    void remove(std::int64_t moduleId, const std::string& taskType) override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
