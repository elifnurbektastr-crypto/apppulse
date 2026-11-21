#pragma once
// -----------------------------------------------------------------------------
// SqliteIssueRepository - IIssueRepository'nin SQLite uygulaması (tablo: issue)
// -----------------------------------------------------------------------------

#include "domain/IIssueRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteIssueRepository final : public domain::IIssueRepository {
public:
    explicit SqliteIssueRepository(SqliteDatabase& database);

    void save(domain::Issue& issue) override;
    std::optional<domain::Issue> findById(std::int64_t id) const override;
    std::vector<domain::Issue> findByModule(std::int64_t moduleId) const override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
