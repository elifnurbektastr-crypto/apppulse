#pragma once
// -----------------------------------------------------------------------------
// Testler için deneme üretme yardımcıları
// -----------------------------------------------------------------------------
// Hesaplama testlerinde onlarca deneme gerekiyor; her birini tarih metinleriyle
// elle yazmak testi okunmaz yapardı. Burada yalnızca testi ilgilendiren
// parametreler (süre, sonuç, olaylar) verilir.

#include "domain/FrictionEvent.h"
#include "domain/TaskAttempt.h"
#include "domain/WorkaroundEvent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace apppulse::testing {

inline const domain::DateTime kTestStart = domain::DateTime::parse("2026-11-18T09:00:00");

// 'durationMinutes' süren, bitmiş bir deneme (olaysız).
inline domain::TaskAttempt makeAttempt(
    double durationMinutes,
    domain::TaskOutcome outcome = domain::TaskOutcome::SistemdeTamamlandi,
    std::int64_t moduleId = 1, const std::string& taskType = "stok_guncelleme")
{
    return domain::TaskAttempt(moduleId, taskType, "u_test", kTestStart,
                               kTestStart.plusMinutes(durationMinutes), outcome);
}

// Bitiş zamanı bilinmeyen deneme (örn. terk edilmiş, süre ölçülemiyor).
inline domain::TaskAttempt makeOpenAttempt(std::int64_t moduleId = 1,
                                           const std::string& taskType = "stok_guncelleme")
{
    return domain::TaskAttempt(moduleId, taskType, "u_test", kTestStart, std::nullopt,
                               domain::TaskOutcome::Terk);
}

// Bölüm 3 senaryosunun olayları: 3 tekrarlı hata + 20 dk Excel.
// Varsayılan varsayımlarla yedek tahmin = 3 × 5 + 20 = 35 dk.
inline void addScenarioEvents(domain::TaskAttempt& attempt)
{
    attempt.addEvent(std::make_unique<domain::FrictionEvent>(
        kTestStart.plusMinutes(5), domain::DataSource::Otomatik, domain::FrictionKind::Hata, 2, 3));
    attempt.addEvent(std::make_unique<domain::WorkaroundEvent>(
        kTestStart.plusMinutes(10), domain::DataSource::CalisanBildirimi, "Excel", 20.0));
}

} // namespace apppulse::testing
