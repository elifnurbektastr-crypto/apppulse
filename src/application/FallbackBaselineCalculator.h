#pragma once
// -----------------------------------------------------------------------------
// FallbackBaselineCalculator - önce birinci yöntem, sonuç yoksa ikinci yöntem
// -----------------------------------------------------------------------------
// Onaylanan seçim kuralını uygular (docs/VARSAYIMLAR.md, Bölüm 2):
//     FallbackBaselineCalculator calculator(manual, median);
//   "Yönetici MANUEL bir değer girmişse o; girmemişse medyan."
//
// Kendisi de bir IBaselineCalculator'dır; yani onu kullanan kod (kayıp hesabı)
// tek bir yöntemle mi yoksa birleşik kuralla mı çalıştığını bilmez.
// Neden ayrı sınıf? Seçim kuralını kayıp hesabının ya da servislerin içine
// gömmek yerine adı olan, tek başına test edilebilen bir yere koyuyoruz.

#include "application/IBaselineCalculator.h"

namespace apppulse::application {

class FallbackBaselineCalculator final : public IBaselineCalculator {
public:
    // İki hesaplayıcıya da sahip değil (referans); onlar bu nesneden uzun yaşamalı.
    FallbackBaselineCalculator(const IBaselineCalculator& primary, const IBaselineCalculator& fallback);

    std::optional<double> expectedMinutes(std::int64_t moduleId, const std::string& taskType,
                                          const std::vector<domain::TaskAttempt>& attempts,
                                          const domain::Assumptions& assumptions) const override;

private:
    const IBaselineCalculator& primary_;
    const IBaselineCalculator& fallback_;
};

} // namespace apppulse::application
