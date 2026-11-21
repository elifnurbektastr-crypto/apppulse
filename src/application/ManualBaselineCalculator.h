#pragma once
// -----------------------------------------------------------------------------
// ManualBaselineCalculator - yöneticinin girdiği beklenen süreyi kullanır
// -----------------------------------------------------------------------------
// Yalnızca yöntemi MANUEL olan kayıtları döndürür. Tablodaki MEDYAN satırları
// "medyan kullan" anlamına gelir; içindeki sayı okunmaz (docs/VARSAYIMLAR.md, Bölüm 2).
//
// Depoya ARAYÜZ üzerinden bağlıdır (ITaskBaselineRepository). Testlerde
// veritabanı yerine bellekte çalışan sahte bir depo verilir.

#include "application/IBaselineCalculator.h"
#include "domain/ITaskBaselineRepository.h"

namespace apppulse::application {

class ManualBaselineCalculator final : public IBaselineCalculator {
public:
    // Depoya sahip değil (referans); depo bu nesneden uzun yaşamalı.
    explicit ManualBaselineCalculator(const domain::ITaskBaselineRepository& repository);

    std::optional<double> expectedMinutes(std::int64_t moduleId, const std::string& taskType,
                                          const std::vector<domain::TaskAttempt>& attempts,
                                          const domain::Assumptions& assumptions) const override;

private:
    const domain::ITaskBaselineRepository& repository_;
};

} // namespace apppulse::application
