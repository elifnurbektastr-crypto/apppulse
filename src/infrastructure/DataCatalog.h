#pragma once
// -----------------------------------------------------------------------------
// DataCatalog - Veritabanındaki veri kaynakları (Tampon 21c)
// -----------------------------------------------------------------------------
// Panelin "Veri kaynağı" listesi: demo ve içe aktarılan her kurum (CSV, ajan). Eskiden içe aktarılan bir
// veriye dönmenin yolu yoktu (yeniden yüklemek yeni bir kopya oluşturuyordu). Tek SQL sorgusu: kurum,
// uygulama, simülasyon mu, ilk ve son deneme. Dönem bu aralıktan seçilir (application/AnalysisPeriod).

#include "domain/DateTime.h"
#include "infrastructure/SqliteDatabase.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::infrastructure {

struct DataSourceInfo {
    std::int64_t organizationId = 0;
    std::int64_t applicationId = 0;
    std::string organizationName;
    std::string applicationName;
    bool simulated = false;
    std::optional<domain::DateTime> firstAttempt;   // deneme yoksa boş
    std::optional<domain::DateTime> lastAttempt;
    std::int64_t attemptCount = 0;
};

// Kurum başına ilk uygulama (her kurumda bir uygulama var), kurum numarasına göre.
std::vector<DataSourceInfo> listDataSources(SqliteDatabase& database);

} // namespace apppulse::infrastructure
