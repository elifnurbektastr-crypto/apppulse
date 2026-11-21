#pragma once
// -----------------------------------------------------------------------------
// Statistics - küçük istatistik yardımcıları
// -----------------------------------------------------------------------------

#include <optional>
#include <vector>

namespace apppulse::application {

// Medyan: Sıralanmış listenin ortasındaki değer. Çift sayıda elemanda
// ortadaki iki değerin ortalaması. Liste boşsa boş optional.
//
// Neden ortalama değil? (Karar 9) Örnek: 10, 11, 12, 13, 480 dakika.
//   Ortalama = 105 dk  (tek bir unutulmuş ekran sonucu bozuyor)
//   Medyan   = 12 dk   (tipik süreyi doğru gösteriyor)
//
// Parametre neden DEĞERLE (kopya) alınıyor? Sıralama listeyi değiştirir;
// çağıranın listesini bozmamak için kendi kopyamızı sıralıyoruz. Çağıran
// listeye artık ihtiyaç duymuyorsa std::move ile verip kopyadan kaçınabilir.
std::optional<double> median(std::vector<double> values);

} // namespace apppulse::application
