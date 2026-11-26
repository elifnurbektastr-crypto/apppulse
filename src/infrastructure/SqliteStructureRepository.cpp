#include "infrastructure/SqliteStructureRepository.h"

#include "infrastructure/SqliteQueryHelpers.h"

namespace apppulse::infrastructure {

using namespace apppulse::domain;
using detail::queryList;
using detail::queryOne;
using detail::requireUpdated;

namespace {

// SELECT sütun sırası: id, organization_id, name, investment_cost (vb.)
const char* const kSelectOrganization = "SELECT id, name, simulated FROM organization";
const char* const kSelectApplication  = "SELECT id, organization_id, name, investment_cost FROM application";
const char* const kSelectModule       = "SELECT id, application_id, name, annual_attempt_volume FROM module";

Organization readOrganization(const SqliteStatement& row)
{
    Organization organization(row.getText(1));
    organization.setId(row.getInt64(0));
    organization.setSimulated(row.getInt64(2) != 0);
    return organization;
}

Application readApplication(const SqliteStatement& row)
{
    Application application(row.getInt64(1), row.getText(2), row.getOptionalDouble(3));
    application.setId(row.getInt64(0));
    return application;
}

Module readModule(const SqliteStatement& row)
{
    Module module(row.getInt64(1), row.getText(2));
    module.setId(row.getInt64(0));
    module.setAnnualAttemptVolume(row.getOptionalDouble(3));
    return module;
}

} // namespace (anonim)

SqliteStructureRepository::SqliteStructureRepository(SqliteDatabase& database)
    : database_(database)
{
}

// --- Kaydetme: id yoksa INSERT, varsa UPDATE ---------------------------------------

void SqliteStructureRepository::save(Organization& organization)
{
    if (!organization.id().has_value()) {
        SqliteStatement insert(database_, "INSERT INTO organization (name, simulated) VALUES (?, ?)");
        insert.bind(1, organization.name());
        insert.bind(2, static_cast<std::int64_t>(organization.simulated() ? 1 : 0));
        insert.step();
        organization.setId(database_.lastInsertRowId());   // INSERT başarılıysa
        return;
    }
    SqliteStatement update(database_, "UPDATE organization SET name = ?, simulated = ? WHERE id = ?");
    update.bind(1, organization.name());
    update.bind(2, static_cast<std::int64_t>(organization.simulated() ? 1 : 0));
    update.bind(3, *organization.id());
    update.step();
    requireUpdated(database_, "Kurum", *organization.id());
}

void SqliteStructureRepository::save(Application& application)
{
    if (!application.id().has_value()) {
        SqliteStatement insert(database_,
            "INSERT INTO application (organization_id, name, investment_cost) VALUES (?, ?, ?)");
        insert.bind(1, application.organizationId());
        insert.bind(2, application.name());
        insert.bind(3, application.investmentCost());   // boşsa NULL
        insert.step();
        application.setId(database_.lastInsertRowId());
        return;
    }
    SqliteStatement update(database_,
        "UPDATE application SET organization_id = ?, name = ?, investment_cost = ? WHERE id = ?");
    update.bind(1, application.organizationId());
    update.bind(2, application.name());
    update.bind(3, application.investmentCost());
    update.bind(4, *application.id());
    update.step();
    requireUpdated(database_, "Uygulama", *application.id());
}

void SqliteStructureRepository::save(Module& module)
{
    if (!module.id().has_value()) {
        SqliteStatement insert(database_,
            "INSERT INTO module (application_id, name, annual_attempt_volume) VALUES (?, ?, ?)");
        insert.bind(1, module.applicationId());
        insert.bind(2, module.name());
        insert.bind(3, module.annualAttemptVolume());   // boşsa NULL
        insert.step();
        module.setId(database_.lastInsertRowId());
        return;
    }
    SqliteStatement update(database_,
        "UPDATE module SET application_id = ?, name = ?, annual_attempt_volume = ? WHERE id = ?");
    update.bind(1, module.applicationId());
    update.bind(2, module.name());
    update.bind(3, module.annualAttemptVolume());
    update.bind(4, *module.id());
    update.step();
    requireUpdated(database_, "Modül", *module.id());
}

// --- Okuma ---------------------------------------------------------------------------

std::optional<Organization> SqliteStructureRepository::findOrganization(std::int64_t id) const
{
    return queryOne<Organization>(database_, std::string(kSelectOrganization) + " WHERE id = ?",
                                  id, readOrganization);
}

std::vector<Organization> SqliteStructureRepository::findAllOrganizations() const
{
    return queryList<Organization>(database_, std::string(kSelectOrganization) + " ORDER BY id",
                                   std::nullopt, readOrganization);
}

std::optional<Application> SqliteStructureRepository::findApplication(std::int64_t id) const
{
    return queryOne<Application>(database_, std::string(kSelectApplication) + " WHERE id = ?",
                                 id, readApplication);
}

std::vector<Application>
SqliteStructureRepository::findApplicationsByOrganization(std::int64_t organizationId) const
{
    return queryList<Application>(database_,
        std::string(kSelectApplication) + " WHERE organization_id = ? ORDER BY id",
        organizationId, readApplication);
}

std::optional<Module> SqliteStructureRepository::findModule(std::int64_t id) const
{
    return queryOne<Module>(database_, std::string(kSelectModule) + " WHERE id = ?", id, readModule);
}

std::vector<Module> SqliteStructureRepository::findModulesByApplication(std::int64_t applicationId) const
{
    return queryList<Module>(database_,
        std::string(kSelectModule) + " WHERE application_id = ? ORDER BY id",
        applicationId, readModule);
}

} // namespace apppulse::infrastructure
