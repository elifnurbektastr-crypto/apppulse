#include "application/FixRecording.h"

#include "domain/DomainError.h"
#include "domain/Enums.h"
#include "domain/Intervention.h"
#include "domain/Issue.h"

namespace apppulse::application {

using namespace apppulse::domain;

std::int64_t markFixApplied(IIssueRepository& issues, IInterventionRepository& interventions, std::int64_t issueId,
                            const DateTime& appliedAt, const std::optional<std::string>& note, const DateTime& now)
{
    std::optional<Issue> issue = issues.findById(issueId);
    if (!issue.has_value()) {
        throw DomainError("Sorun bulunamadı (id: " + std::to_string(issueId) + ")");
    }
    if (issue->status() == IssueStatus::Cozuldu) {
        throw DomainError("\"" + issue->title() + "\" zaten çözüldü olarak kayıtlı: düzeltme ikinci kez kaydedilmez");
    }
    if (appliedAt > now) {
        throw DomainError("Uygulama tarihi gelecekte olamaz (" + appliedAt.toString() + ")");
    }
    // Boş not kaydedilmez (boşluklardan ibaret metin "not yok" demektir).
    std::optional<std::string> cleanNote;
    if (note.has_value() && note->find_first_not_of(" \t\r\n") != std::string::npos) {
        cleanNote = note;
    }
    Intervention fix(issueId, appliedAt, cleanNote);
    interventions.save(fix);
    issue->setStatus(IssueStatus::Cozuldu);
    issues.save(*issue);
    return *fix.id();
}

} // namespace apppulse::application
