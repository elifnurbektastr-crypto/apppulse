#pragma once
// -----------------------------------------------------------------------------
// SqliteInterventionRepository - IInterventionRepository'nin SQLite uygulaması
// -----------------------------------------------------------------------------

#include "domain/IInterventionRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteInterventionRepository final : public domain::IInterventionRepository {
public:
    explicit SqliteInterventionRepository(SqliteDatabase& database);

    void save(domain::Intervention& intervention) override;
    std::vector<domain::Intervention> findByIssue(std::int64_t issueId) const override;
    std::vector<domain::Intervention> findByModule(std::int64_t moduleId) const override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
