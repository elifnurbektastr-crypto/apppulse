#pragma once
// -----------------------------------------------------------------------------
// AttemptRules - denemelerle ilgili, birden çok hesabın paylaştığı kurallar
// -----------------------------------------------------------------------------
// Aykırı değer kuralı hem medyan hesabında hem kayıp hesabında kullanılıyor.
// Tek yerde tanımlanırsa iki hesap hiçbir zaman farklı kural uygulamaz.

#include "domain/Assumptions.h"
#include "domain/TaskAttempt.h"

#include <cstdint>
#include <string>

namespace apppulse::application {

// Süresi biliniyor ve aykırı değer sınırını (varsayılan 480 dk) AŞIYORSA true.
// Süresi bilinmeyen deneme aykırı DEĞİLDİR; o "ölçülemeyen" bir denemedir
// ve yedek tahminle değerlendirilir (docs/VARSAYIMLAR.md, Bölüm 3).
bool isOutlier(const domain::TaskAttempt& attempt, const domain::Assumptions& assumptions);

// Medyan (beklenen süre) hesabına girebilir mi? (docs/VARSAYIMLAR.md, Bölüm 2)
//   - aynı modül ve iş türü
//   - sonuç SISTEMDE_TAMAMLANDI
//   - hiç olayı yok ("hatasız": sürtünme de kaçış da yok)
//   - süresi biliniyor, 0'dan büyük ve aykırı değil
bool isEligibleForBaseline(const domain::TaskAttempt& attempt, std::int64_t moduleId,
                           const std::string& taskType, const domain::Assumptions& assumptions);

} // namespace apppulse::application
