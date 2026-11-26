#include "application/IssueClassification.h"

#include <algorithm>
#include <cmath>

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

EconomicsChange updateIssueEconomics(IIssueRepository& issues, std::int64_t issueId,
                                     std::optional<double> solutionCost, std::optional<double> remediableRatio)
{
    std::optional<Issue> issue = issues.findById(issueId);
    if (!issue.has_value()) {
        throw DomainError("Sorun bulunamadı (id: " + std::to_string(issueId) + ")");
    }
    if (solutionCost && (!std::isfinite(*solutionCost) || *solutionCost < 0.0)) {
        throw DomainError("Çözüm maliyeti eksi olamaz");
    }
    if (remediableRatio && (!std::isfinite(*remediableRatio) || *remediableRatio < 0.0 || *remediableRatio > 1.0)) {
        throw DomainError("Giderilebilir oran 0 ile 1 arasında olmalı (ör. 0,6 ya da %60)");
    }
    EconomicsChange change{issue->title(), issue->solutionCost(), issue->solutionCost(), issue->remediableRatio(),
                           issue->remediableRatio()};
    if (solutionCost) {
        issue->setSolutionCost(*solutionCost);
        change.newCost = *solutionCost;
    }
    if (remediableRatio) {
        const double r = *remediableRatio;
        issue->setRemediableRatios(std::max(0.0, r - kRemediableRatioSpread), r,
                                   std::min(1.0, r + kRemediableRatioSpread));
        change.newRatio = r;
    }
    issues.save(*issue);
    return change;
}

} // namespace apppulse::application
