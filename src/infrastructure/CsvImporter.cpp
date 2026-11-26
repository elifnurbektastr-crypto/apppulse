#include "infrastructure/CsvImporter.h"

#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/Issue.h"
#include "domain/WorkaroundEvent.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTransaction.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

constexpr int kImportedSeverity = 2;              // CSV'de şiddet yok: orta
constexpr double kRatioSpread = 0.2;              // oran aralığı: beklenen ± 0,2 (demo varsayılanı 0,3–0,5–0,7)
const char* const kImportedCategory = "ice_aktarma";

// Kurum adı tabloda benzersiz (UNIQUE): Aynı klasör ikinci kez yüklenirse "(2)" eklenir.
std::string uniqueOrganizationName(const SqliteStructureRepository& structure, const std::string& base)
{
    std::set<std::string> taken;
    for (const Organization& organization : structure.findAllOrganizations()) {
        taken.insert(organization.name());
    }
    std::string name = base;
    for (int n = 2; taken.count(name) > 0; ++n) {
        name = base + " (" + std::to_string(n) + ")";
    }
    return name;
}

} // namespace (anonim)

ImportSummary importIntoDatabase(SqliteDatabase& database, const ImportData& data, const std::string& sourceName,
                                 std::int64_t assumptionsFrom, const std::string& sourceKind, bool simulated)
{
    if (!data.ok()) {
        throw DomainError("İçe aktarma: veri denetimden geçmedi (" + std::to_string(data.errors.size()) + " hata)");
    }
    if (data.attempts.empty()) {
        throw DomainError("İçe aktarma: hiç deneme yok");
    }
    SqliteStructureRepository structure(database);
    SqliteIssueRepository issues(database);
    SqliteTaskAttemptRepository attempts(database);
    SqliteAssumptionsRepository assumptions(database);
    const std::optional<Assumptions> copied = assumptions.findByOrganization(assumptionsFrom);
    if (!copied.has_value()) {
        throw DomainError("İçe aktarma: varsayımları kopyalanacak kurumun varsayımı yok");
    }

    ImportSummary summary;
    SqliteTransaction transaction(database);   // ya hepsi ya hiçbiri (karar 5)

    Organization organization(uniqueOrganizationName(structure, sourceKind + ": " + sourceName));
    organization.setSimulated(simulated);
    structure.save(organization);
    Application application(*organization.id(), kImportedApplicationName);   // yatırım tutarı boş
    structure.save(application);
    assumptions.save(*organization.id(), *copied);
    summary.organizationId = *organization.id();
    summary.applicationId = *application.id();
    summary.organizationName = organization.name();
    summary.applicationName = application.name();

    // Modüller: önce denemelerde, sonra sorun listesinde görülme sırasıyla.
    std::map<std::string, std::int64_t> moduleIds;
    auto moduleId = [&](const std::string& name) {
        const auto found = moduleIds.find(name);
        if (found != moduleIds.end()) {
            return found->second;
        }
        Module module(*application.id(), name);
        structure.save(module);
        moduleIds[name] = *module.id();
        return *module.id();
    };
    for (const ImportedAttempt& attempt : data.attempts) {
        moduleId(attempt.module);
    }

    // Sorunlar: önce sorun listesi (bilgileriyle), sonra denemelerde geçip listede olmayanlar.
    std::map<std::pair<std::string, std::string>, std::int64_t> issueIds;   // (modül, başlık) -> id
    auto addIssue = [&](const std::string& module, const std::string& title, RootCause cause, double cost,
                        double ratio) {
        Issue issue(moduleId(module), title, kImportedCategory, cause);
        issue.setSolutionCost(cost);
        issue.setRemediableRatios(std::max(0.0, ratio - kRatioSpread), ratio, std::min(1.0, ratio + kRatioSpread));
        issues.save(issue);
        issueIds[{module, title}] = *issue.id();
    };
    for (const ImportedIssue& issue : data.issues) {
        addIssue(issue.module, issue.title, issue.rootCause, issue.solutionCost, issue.remediableRatio);
    }
    for (const ImportedAttempt& attempt : data.attempts) {
        for (const std::string& title : attempt.issues) {
            if (issueIds.count({attempt.module, title}) == 0) {
                addIssue(attempt.module, title, RootCause::TeknikHata, 0.0, 0.5);   // karar 2: varsayılanlar
                ++summary.defaultedIssueCount;
            }
        }
    }

    // Denemeler ve olayları.
    DateTime first = data.attempts.front().startedAt;
    DateTime last = first;
    for (const ImportedAttempt& row : data.attempts) {
        first = std::min(first, row.startedAt, [](const DateTime& a, const DateTime& b) { return a < b; });
        last = std::max(last, row.startedAt, [](const DateTime& a, const DateTime& b) { return a < b; });

        TaskAttempt attempt(moduleId(row.module), row.taskType, row.userCode, row.startedAt, row.endedAt, row.outcome);
        attempt.setWorkUnits(row.workUnits);
        for (std::size_t i = 0; i < row.issues.size(); ++i) {
            auto event = std::make_unique<FrictionEvent>(row.startedAt, DataSource::Otomatik, FrictionKind::Hata,
                                                         kImportedSeverity,
                                                         i == 0 ? row.retryCount : std::nullopt);
            event->setIssueId(issueIds.at({row.module, row.issues[i]}));
            attempt.addEvent(std::move(event));
        }
        if (row.issues.empty() && row.retryCount.has_value()) {
            // Sorunu belirsiz hata: sınıflandırılmamış kayba gider.
            attempt.addEvent(std::make_unique<FrictionEvent>(row.startedAt, DataSource::Otomatik, FrictionKind::Hata,
                                                             kImportedSeverity, row.retryCount));
        }
        if (row.escapeTool.has_value()) {
            auto escape = std::make_unique<WorkaroundEvent>(row.startedAt, DataSource::CalisanBildirimi,
                                                            *row.escapeTool, *row.escapeMinutes);
            if (!row.issues.empty()) {
                escape->setIssueId(issueIds.at({row.module, row.issues.front()}));
            }
            attempt.addEvent(std::move(escape));
        }
        attempts.save(attempt);
    }

    transaction.commit();
    summary.moduleCount = moduleIds.size();
    summary.issueCount = issueIds.size();
    summary.attemptCount = data.attempts.size();
    summary.period = application::chooseAnalysisPeriod(first, last);
    return summary;
}

} // namespace apppulse::infrastructure
