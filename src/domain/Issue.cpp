#include "domain/Issue.h"

#include "domain/DomainError.h"
#include "domain/Validation.h"

#include <utility>

namespace apppulse::domain {

Issue::Issue(std::int64_t moduleId, std::string title, std::string category, RootCause rootCause)
    : moduleId_(moduleId)
    , title_(std::move(title))
    , category_(std::move(category))
    , rootCause_(rootCause)
{
    validation::requirePositiveId(moduleId_, "Modül kimliği");
    validation::requireNotBlank(title_, "Sorun başlığı");
    validation::requireNotBlank(category_, "Sorun kategorisi");
}

void Issue::setId(std::int64_t id)
{
    validation::requirePositiveId(id, "Sorun kimliği");
    id_ = id;
}

void Issue::setSolutionCost(double cost)
{
    validation::requireAtLeast(cost, 0.0, "Çözüm maliyeti");
    solutionCost_ = cost;
}

void Issue::setRemediableRatios(double low, double expected, double high)
{
    // Önce HEPSİNİ doğrula, sonra HEPSİNİ ata. Böylece bir hata durumunda
    // nesne yarı güncellenmiş kalmaz (güçlü istisna garantisi).
    validation::requireBetween(low, 0.0, 1.0, "Giderilebilir oran (kötümser)");
    validation::requireBetween(expected, 0.0, 1.0, "Giderilebilir oran (beklenen)");
    validation::requireBetween(high, 0.0, 1.0, "Giderilebilir oran (iyimser)");
    if (!(low <= expected && expected <= high)) {
        throw DomainError("Giderilebilir oranlar kötümser <= beklenen <= iyimser sırasında olmalı");
    }

    remediableRatioLow_ = low;
    remediableRatio_ = expected;
    remediableRatioHigh_ = high;
}

} // namespace apppulse::domain
