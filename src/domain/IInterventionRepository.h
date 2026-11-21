#pragma once
// -----------------------------------------------------------------------------
// IInterventionRepository - uygulanan iyileştirmeleri saklama arayüzü (tablo: intervention)
// -----------------------------------------------------------------------------

#include "domain/Intervention.h"

#include <cstdint>
#include <vector>

namespace apppulse::domain {

class IInterventionRepository {
public:
    virtual ~IInterventionRepository() = default;

    // Yeni kaydı ekler ve id atar. Zaten kaydedilmişse (id dolu) DomainError:
    // İyileştirme kaydı bir ölçüm gibidir, sonradan değiştirilmez.
    virtual void save(Intervention& intervention) = 0;

    virtual std::vector<Intervention> findByIssue(std::int64_t issueId) const = 0;

    // Bir modülün sorunlarına uygulanmış tüm iyileştirmeler, tarihe göre sıralı.
    virtual std::vector<Intervention> findByModule(std::int64_t moduleId) const = 0;
};

} // namespace apppulse::domain
