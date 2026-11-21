#pragma once
// -----------------------------------------------------------------------------
// SqliteAssumptionsRepository - IAssumptionsRepository'nin SQLite uygulaması
// -----------------------------------------------------------------------------
// İki tabloya yayılır: 'assumption' (kurum başına tek satır) ve
// 'confidence_weight' (kurum + veri kaynağı başına bir satır).
// Kaydetme tek transaction'dır: varsayımlar ve katsayılar birlikte değişir;
// yarısı eski yarısı yeni bir varsayım seti tutarsız rakamlar üretirdi.

#include "domain/IAssumptionsRepository.h"

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteAssumptionsRepository final : public domain::IAssumptionsRepository {
public:
    explicit SqliteAssumptionsRepository(SqliteDatabase& database);

    std::optional<domain::Assumptions> findByOrganization(std::int64_t organizationId) const override;
    void save(std::int64_t organizationId, const domain::Assumptions& assumptions) override;

private:
    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
