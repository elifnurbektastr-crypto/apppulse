#include "application/ChartScale.h"

#include "domain/DomainError.h"

#include <cmath>

namespace apppulse::application {

double AxisScale::fraction(double value) const
{
    return (value - min) / (max - min);   // niceScale max > min garanti eder
}

namespace {

// Kaba adımı 1, 2, 2,5, 5, 10 × 10^n'e yukarı yuvarlar.
double niceStep(double rough)
{
    const double magnitude = std::pow(10.0, std::floor(std::log10(rough)));
    const double residual = rough / magnitude;
    double nice = 10.0;
    if (residual <= 1.0) {
        nice = 1.0;
    } else if (residual <= 2.0) {
        nice = 2.0;
    } else if (residual <= 2.5) {
        nice = 2.5;
    } else if (residual <= 5.0) {
        nice = 5.0;
    }
    return nice * magnitude;
}

} // namespace (anonim)

AxisScale niceScale(double dataMin, double dataMax, int maxTicks)
{
    if (maxTicks < 1 || !(dataMin <= dataMax) || !std::isfinite(dataMin) || !std::isfinite(dataMax)) {
        throw domain::DomainError("Grafik ölçeği için geçersiz aralık");
    }
    if (dataMin == dataMax) {
        // Tek değer: 0'dan o değere kadar göster (hepsi 0 ise 0 … 1).
        if (dataMin > 0.0) {
            dataMin = 0.0;
        } else if (dataMax < 0.0) {
            dataMax = 0.0;
        } else {
            dataMax = 1.0;
        }
    }

    AxisScale scale;
    scale.step = niceStep((dataMax - dataMin) / maxTicks);
    scale.min = std::floor(dataMin / scale.step) * scale.step;
    scale.max = std::ceil(dataMax / scale.step) * scale.step;

    // Çizgiler indeksle üretilir (min + i × adım): toplayarak gitmek kayan nokta
    // hatası biriktirirdi (0,1 + 0,1 + 0,1 ≠ 0,3).
    const int count = static_cast<int>(std::lround((scale.max - scale.min) / scale.step));
    for (int i = 0; i <= count; ++i) {
        double tick = scale.min + i * scale.step;
        if (std::abs(tick) < scale.step * 1e-9) {
            tick = 0.0;   // -0,0000001 gibi değerler "0" yazılsın
        }
        scale.ticks.push_back(tick);
    }
    return scale;
}

} // namespace apppulse::application
