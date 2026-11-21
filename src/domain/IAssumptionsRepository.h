#pragma once
// -----------------------------------------------------------------------------
// IAssumptionsRepository - kurumun varsayımlarını saklama arayüzü
// -----------------------------------------------------------------------------
// Assumptions bir "değer nesnesi"dir: kendi id'si yok, kuruma aittir. Bu yüzden
// kurum kimliği ayrı parametre olarak verilir; Assumptions sınıfına
// organizationId alanı eklemedik (varsayımların "kime ait olduğu" saklama
// bilgisidir, hesaplamayı ilgilendirmez).

#include "domain/Assumptions.h"

#include <cstdint>
#include <optional>

namespace apppulse::domain {

class IAssumptionsRepository {
public:
    virtual ~IAssumptionsRepository() = default;

    // Kurumun varsayımları henüz girilmemişse BOŞ döner. Bilerek varsayılan
    // bir Assumptions üretmiyoruz: saatlik maliyetin varsayılanı yok ve
    // uydurulmamalı (Assumptions.h'deki gerekçe). Çağıran yöneticiden ister.
    virtual std::optional<Assumptions> findByOrganization(std::int64_t organizationId) const = 0;

    // Varsa günceller, yoksa ekler (tüm güven katsayıları dahil, tek işlemde).
    virtual void save(std::int64_t organizationId, const Assumptions& assumptions) = 0;
};

} // namespace apppulse::domain
