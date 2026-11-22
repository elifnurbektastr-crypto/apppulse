#pragma once
// -----------------------------------------------------------------------------
// LossAllocation - bir denemenin kaybını sorunlara dağıtma (Bölüm 7.3)
// -----------------------------------------------------------------------------
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 5):
//
//   ÖLÇÜLEN kayıp (Measured):
//     - Olay yoksa: kaybın tamamı "sınıflandırılmamış", kaynak OTOMATIK
//       (zaman damgası ölçümü).
//     - Olay varsa: kayıp TÜM olaylar arasında eşit bölünür. Her pay olayın
//       sorununa gider; sorunu olmayan olayın payı "sınıflandırılmamış" olur.
//       Güven katsayısı o olayın kaynağından gelir.
//
//   TAHMİNİ kayıp (Estimated):
//     - Her olay KENDİ tahminini kendi sorununa götürür (hata 15 dk, Excel 20 dk).
//       Tahmin zaten olay bazında hesaplandığı için eşit bölmek bilgiyi bozardı.
//
//   Kayıp 0 ise (yavaş değil, aykırı, olaysız tahmin) pay üretilmez.
//
//   Tampon 8 (onaylı istisna, VARSAYIMLAR Bölüm 5):
//     - ŞÜPHELİ kaçış olayları (SUPHELI_KACIS) eşit bölmeye KATILMAZ: Bunlar bir
//       varsayımdır; ölçülen süre gözlenen olaylara ait kalır. (Katılsalardı, düşük
//       katsayıları yüzünden şüphe eklemek kaybı AZALTIRDI.)
//     - TERK edilen denemedeki kaçış olayları (şüpheli ya da teyitli) ölçülen kaybın
//       ÜSTÜNE eklenir: Kendi dakikası, kendi kaynağının katsayısıyla. Bu süre sistem
//       dışında geçtiği için ölçülen sürenin içinde değildir. Ölçüm değil bildirim/tahmin
//       olduğu için dayanağı Estimated'dır. ("Olaylar kaybı açıklar, üstüne eklenmez"
//       kuralının tek, bilinçli istisnası.)
//     - Başka yolda tamamlanan denemelerde Excel süresi ölçülen sürenin İÇİNDEDİR;
//       oradaki kaçışlar eskisi gibi eşit bölmeye katılır.
//
// Neden kalanı bilinen sorunlara değil de "sınıflandırılmamış"a veriyoruz?
//   Temkinli seçim: Sorunu belirsiz kaybı bilinen sorunlara yüklemek onları
//   olduğundan pahalı gösterir ve yanlış önceliklendirmeye yol açar.
//
// Not: Eşit bölme basit bir kuraldır, ayarlanabilir bir varsayım olarak
// belgelenmiştir; ileride şiddete göre ağırlıklandırılabilir (Bölüm 7.3).

#include "application/LossCalculator.h"
#include "domain/Assumptions.h"
#include "domain/Enums.h"
#include "domain/TaskAttempt.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace apppulse::application {

// Kaybın bir parçası: kime ait, kaç dakika, hangi kaynağa dayanıyor.
struct LossShare {
    std::optional<std::int64_t> issueId;   // boş = sınıflandırılmamış
    double minutes = 0.0;
    domain::DataSource source = domain::DataSource::Otomatik;
    // Bu payın dayanağı: Genelde denemenin dayanağıyla aynıdır; sistem dışı kaçış
    // süresi (Tampon 8) ölçülen bir denemede de Estimated'dır.
    LossBasis basis = LossBasis::Measured;
};

std::vector<LossShare> allocateLoss(const domain::TaskAttempt& attempt, const AttemptLoss& loss,
                                    const domain::Assumptions& assumptions);

} // namespace apppulse::application
