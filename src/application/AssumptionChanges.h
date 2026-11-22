#pragma once
// -----------------------------------------------------------------------------
// AssumptionChanges - "Kaydet" sonrası neyin değiştiğini anlatan metin (Tampon 10a)
// -----------------------------------------------------------------------------
// Sorun: Kaydedince durum çubuğunda her seferinde aynı metin yazıyordu; değer değişse de
// değişmese de ekran aynı görünüyor, kaydetmenin işe yarayıp yaramadığı anlaşılmıyordu.
// Çözüm (onaylı karar 1): "önce → sonra" mesajı. Örn:
//   "saatlik maliyet 300 → 450 TL/saat", "yatırım 2.500.000 TL → bilinmiyor".
//
// Neden application'da (ui değil)? Metin kuralı (hangi alan, kaç ondalık, birim) Qt'siz
// test edilebilsin; panel yalnızca gösterir. Sayılar bilgisayarın dil ayarından bağımsız
// Türkçe biçimdedir (binlik nokta, ondalık virgül).

#include "domain/Assumptions.h"

#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

// 2500000 -> "2.500.000", 1.333 (2 ondalık) -> "1,33", -9771.5 (0) -> "-9.772".
std::string turkishNumber(double value, int decimals);

// Değişen her alan için bir ifade, formdaki sırayla. Hiçbir şey değişmediyse boş liste.
// Yatırım boş = "bilinmiyor".
std::vector<std::string> describeAssumptionChanges(const domain::Assumptions& before, const domain::Assumptions& after,
                                                   std::optional<double> investmentBefore,
                                                   std::optional<double> investmentAfter);

// Tampon 14b: Modülün yıllık işlem sayısı değiştiyse "yıllık işlem sayısı (Stok) bilinmiyor → 2.730",
// değişmediyse boş. Boş optional = bilinmiyor.
std::optional<std::string> describeAnnualVolumeChange(const std::string& moduleName, std::optional<double> before,
                                                      std::optional<double> after);

} // namespace apppulse::application
