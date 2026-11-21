#include "application/Statistics.h"

#include <algorithm>

namespace apppulse::application {

std::optional<double> median(std::vector<double> values)
{
    if (values.empty()) {
        return std::nullopt;
    }
    // std::sort: STL'in sıralama algoritması (ortalama O(n log n)).
    // Alternatif: std::nth_element yalnızca ortadaki elemanı yerine koyar
    // (O(n), daha hızlı) ama çift sayıda elemanda iki adım gerekir. Demo veri
    // boyutlarında fark önemsiz; okunabilirlik için sort seçildi.
    std::sort(values.begin(), values.end());

    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1) {
        return values[middle];
    }
    return (values[middle - 1] + values[middle]) / 2.0;
}

} // namespace apppulse::application
