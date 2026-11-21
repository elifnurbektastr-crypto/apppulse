#pragma once
// -----------------------------------------------------------------------------
// SqliteStructureRepository - IStructureRepository'nin SQLite uygulaması
// -----------------------------------------------------------------------------
// Tablolar: organization, application, module.
// Her save tek bir SQL ifadesi olduğu için ayrı bir transaction gerekmez
// (SQLite tek ifadeyi zaten bölünmez biçimde çalıştırır).

#include "domain/IStructureRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteStructureRepository final : public domain::IStructureRepository {
public:
    explicit SqliteStructureRepository(SqliteDatabase& database);

    void save(domain::Organization& organization) override;
    void save(domain::Application& application) override;
    void save(domain::Module& module) override;

    std::optional<domain::Organization> findOrganization(std::int64_t id) const override;
    std::vector<domain::Organization> findAllOrganizations() const override;

    std::optional<domain::Application> findApplication(std::int64_t id) const override;
    std::vector<domain::Application> findApplicationsByOrganization(std::int64_t organizationId) const override;

    std::optional<domain::Module> findModule(std::int64_t id) const override;
    std::vector<domain::Module> findModulesByApplication(std::int64_t applicationId) const override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
