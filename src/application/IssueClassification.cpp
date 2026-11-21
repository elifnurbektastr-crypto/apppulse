#include "application/IssueClassification.h"

#include "domain/DomainError.h"

#include <string>

namespace apppulse::application {

using namespace apppulse::domain;

void reclassifyIssue(IIssueRepository& issues, std::int64_t issueId, RootCause newCause)
{
    std::optional<Issue> issue = issues.findById(issueId);
    if (!issue.has_value()) {
        throw DomainError("Sorun bulunamadı (id: " + std::to_string(issueId) + ")");
    }
    issue->setRootCause(newCause);
    issues.save(*issue);   // id dolu -> güncelleme
}

} // namespace apppulse::application
