#pragma once
// -----------------------------------------------------------------------------
// ChartScale - grafik ekseni için "yuvarlak" aralık ve çizgi değerleri (Tampon 6a)
// -----------------------------------------------------------------------------
// Örnek: Veri 0 … 87.777 TL ise eksen 0 … 100.000, çizgiler 0, 20.000, 40.000 …
// Okuyucu 87.777 gibi bir sınırı değil, yuvarlak değerleri görür.
//
// Kural ("nice numbers"): Kaba adım = aralık / en fazla çizgi sayısı. Adım bunun
// üstündeki ilk 1, 2, 2,5, 5 ya da 10 × 10^n değerine yuvarlanır; eksenin alt ve üst
// sınırı adımın katlarına genişletilir (veri her zaman eksenin içinde kalır).
//
// Neden application katmanında? Panel (Qt) bu hesabı kullanır ama hesabın kendisi
// Qt'ye bağlı değil; burada olunca Qt'siz test edilir. Alternatif: ui içinde ayrı,
// Qt'siz bir kütüphane hedefi (bu boyutta gereksiz karmaşıklık).
//
// Çubuk grafiklerde taban çizgisi 0 olmalıdır; bunu çağıran taraf sağlar
// (ör. niceScale(std::min(0.0, enKüçük), std::max(0.0, enBüyük))).

#include <vector>

namespace apppulse::application {

struct AxisScale {
    double min = 0.0;
    double max = 1.0;
    double step = 1.0;
    std::vector<double> ticks;   // min'den max'a, adım aralıklı (ikisi de dahil)

    // Değerin eksendeki yeri: min -> 0, max -> 1. Ekrana çevirmek için piksel boyuyla çarpılır.
    double fraction(double value) const;
};

// dataMin <= dataMax olmalı; maxTicks >= 1 (aksi hâlde DomainError).
// Aralık sıfırsa (tek değer) eksen anlamlı bir genişliğe açılır.
AxisScale niceScale(double dataMin, double dataMax, int maxTicks = 5);

} // namespace apppulse::application
