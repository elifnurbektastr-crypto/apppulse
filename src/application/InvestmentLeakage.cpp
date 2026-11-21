#include "application/InvestmentLeakage.h"

#include "domain/DomainError.h"
#include "domain/Validation.h"

#include <string>

namespace apppulse::application {

using namespace apppulse::domain;

std::optional<double> leakageRatio(double annualLossTl, std::optional<double> investmentTl)
{
    validation::requireAtLeast(annualLossTl, 0.0, "Yıllık kayıp");
    // 0 TL yatırım: oran tanımsız (sıfıra bölme). "Girilmemiş" ile aynı davranır.
    if (!investmentTl.has_value() || *investmentTl <= 0.0) {
        return std::nullopt;
    }
    return annualLossTl / *investmentTl;
}

void updateInvestmentCost(IStructureRepository& structure, std::int64_t applicationId,
                          std::optional<double> investmentTl)
{
    std::optional<Application> application = structure.findApplication(applicationId);
    if (!application.has_value()) {
        throw DomainError("Uygulama bulunamadı (id: " + std::to_string(applicationId) + ")");
    }
    application->setInvestmentCost(investmentTl);   // domain kuralı: >= 0 (değilse DomainError)
    structure.save(*application);                    // id dolu -> güncelleme
}

} // namespace apppulse::application
