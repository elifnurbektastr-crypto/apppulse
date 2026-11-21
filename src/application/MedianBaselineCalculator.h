#pragma once
// -----------------------------------------------------------------------------
// MedianBaselineCalculator - beklenen süre = uygun denemelerin MEDYANI
// -----------------------------------------------------------------------------
// Uygun deneme tanımı: application/AttemptRules.h -> isEligibleForBaseline
// Sonuç saklanmaz, her çağrıda güncel denemelerden hesaplanır.
//
// En az örnek sayısı (varsayılan 5): Daha az uygun deneme varsa sonuç boştur.
// Neden? 1-2 denemenin süresi "normal süre" sayılırsa tek bir hızlı ya da
// yavaş deneme bütün kayıp hesaplarını kaydırırdı. Yedek tahmin daha dürüst.

#include "application/IBaselineCalculator.h"

#include <cstddef>

namespace apppulse::application {

class MedianBaselineCalculator final : public IBaselineCalculator {
public:
    static constexpr std::size_t kDefaultMinimumSampleSize = 5;

    // minimumSampleSize en az 1 olmalı.
    explicit MedianBaselineCalculator(std::size_t minimumSampleSize = kDefaultMinimumSampleSize);

    std::optional<double> expectedMinutes(std::int64_t moduleId, const std::string& taskType,
                                          const std::vector<domain::TaskAttempt>& attempts,
                                          const domain::Assumptions& assumptions) const override;

    std::size_t minimumSampleSize() const { return minimumSampleSize_; }

private:
    std::size_t minimumSampleSize_;
};

} // namespace apppulse::application
