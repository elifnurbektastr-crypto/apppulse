#include "infrastructure/SqliteAssumptionsRepository.h"

#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"
#include "infrastructure/SqliteTransaction.h"

namespace apppulse::infrastructure {

using namespace apppulse::domain;

SqliteAssumptionsRepository::SqliteAssumptionsRepository(SqliteDatabase& database)
    : database_(database)
{
}

std::optional<Assumptions> SqliteAssumptionsRepository::findByOrganization(std::int64_t organizationId) const
{
    SqliteStatement select(database_,
        "SELECT hourly_cost, minutes_per_retry, slowness_threshold, confidence_delta, outlier_max_minutes "
        "FROM assumption WHERE organization_id = ?");
    select.bind(1, organizationId);
    if (!select.step()) {
        return std::nullopt;   // kurum için henüz varsayım girilmemiş
    }

    Assumptions assumptions(select.getDouble(0));
    assumptions.setMinutesPerRetry(select.getDouble(1));
    assumptions.setSlownessThreshold(select.getDouble(2));
    assumptions.setConfidenceDelta(select.getDouble(3));
    assumptions.setOutlierMaxMinutes(select.getDouble(4));

    // Kayıtlı katsayılar varsayılanların üzerine yazılır. Bir kaynak için satır
    // yoksa varsayılan katsayı geçerli kalır (örn. sonradan eklenen yeni bir kaynak).
    SqliteStatement weights(database_,
        "SELECT data_source, weight FROM confidence_weight WHERE organization_id = ?");
    weights.bind(1, organizationId);
    while (weights.step()) {
        assumptions.setConfidenceWeight(parseDataSource(weights.getText(0)), weights.getDouble(1));
    }
    return assumptions;
}

void SqliteAssumptionsRepository::save(std::int64_t organizationId, const Assumptions& assumptions)
{
    SqliteTransaction tx(database_);

    // "UPSERT": Satır yoksa ekle; organization_id zaten varsa (ON CONFLICT)
    // mevcut satırı güncelle. 'excluded', eklenmeye çalışılan yeni değerleri gösterir.
    // Alternatif: önce SELECT ile var mı bak, sonra INSERT ya da UPDATE. İki
    // sorgu ve daha fazla kod; UPSERT tek ifadede aynı işi yapar.
    SqliteStatement upsert(database_,
        "INSERT INTO assumption (organization_id, hourly_cost, minutes_per_retry,"
        "                        slowness_threshold, confidence_delta, outlier_max_minutes) "
        "VALUES (?, ?, ?, ?, ?, ?) "
        "ON CONFLICT (organization_id) DO UPDATE SET"
        "  hourly_cost = excluded.hourly_cost,"
        "  minutes_per_retry = excluded.minutes_per_retry,"
        "  slowness_threshold = excluded.slowness_threshold,"
        "  confidence_delta = excluded.confidence_delta,"
        "  outlier_max_minutes = excluded.outlier_max_minutes");
    upsert.bind(1, organizationId);
    upsert.bind(2, assumptions.hourlyCost());
    upsert.bind(3, assumptions.minutesPerRetry());
    upsert.bind(4, assumptions.slownessThreshold());
    upsert.bind(5, assumptions.confidenceDelta());
    upsert.bind(6, assumptions.outlierMaxMinutes());
    upsert.step();

    SqliteStatement upsertWeight(database_,
        "INSERT INTO confidence_weight (organization_id, data_source, weight) VALUES (?, ?, ?) "
        "ON CONFLICT (organization_id, data_source) DO UPDATE SET weight = excluded.weight");
    for (DataSource source : kAllDataSources) {
        upsertWeight.reset();
        upsertWeight.bind(1, organizationId);
        upsertWeight.bind(2, toString(source));
        upsertWeight.bind(3, assumptions.confidenceWeight(source));
        upsertWeight.step();
    }

    tx.commit();
}

} // namespace apppulse::infrastructure
