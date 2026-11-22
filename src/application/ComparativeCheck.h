#pragma once
// -----------------------------------------------------------------------------
// ComparativeCheck - kayıp atamasının karşılaştırmalı kontrolü (Bölüm 7.3, Tampon 9)
// -----------------------------------------------------------------------------
// Kayıp sorunlara DOLAYLI bir kuralla atanıyor (yavaş denemenin fazla süresi olaylara
// eşit bölünür). Bu kontrol atamayı ikinci, BAĞIMSIZ bir yoldan sınar:
//
//   karşılaştırmalı tahmin = (hatalı medyan − hatasız medyan) × hatalı deneme sayısı
//   oran                   = atanan ölçülmüş dakika / karşılaştırmalı tahmin
//
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 17):
//   - Analiz dönemi ve AYNI iş türü. Hatasız grup = beklenen süre için kullanılan "temiz
//     deneme" tanımı (olaysız, sistemde tamamlanmış, aykırı değil). Hatalı grup = bu
//     soruna bağlı hata (sürtünme) olayı olan, TAMAMLANMIŞ (terk edilmemiş), aykırı
//     olmayan denemeler. Terk edilenler dışarıda: iş bitmediği için süreleri kısa kalır.
//   - Atanan taraf: soruna atanan ÖLÇÜLMÜŞ, ağırlıksız dakika (karşılaştırma da ham
//     ölçülmüş süreden yapılıyor; güven katsayısı ve tahmini kaçış süresi karışmasın).
//   - Etiket: oran 1/1,5 ile 1,5 arasında "tutarlı"; üstünde "atama yüksek olabilir",
//     altında "atama düşük olabilir". Bir grupta 5'ten az deneme varsa "yetersiz veri".
//   - Sorun birden çok iş türünde görülüyorsa her iş türü ayrı karşılaştırılır ve toplanır;
//     yetersiz verili iş türleri toplama girmez (listede görünür).
//   - Kontrolün kendisi TL'yi değiştirmez; ama "atama düşük" sonucunu AnalyticsService kayba
//     tahmin olarak ekler (Tampon 15, S3). Diğer etiketler yalnızca göstergedir. Fark bir korelasyondur,
//     kesin neden değildir: hatalı denemeler başka bir nedenle de yavaş olabilir.

#include "application/SizeBands.h"
#include "domain/Assumptions.h"
#include "domain/TaskAttempt.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

inline constexpr int kMinimumComparisonGroup = 5;   // medyan beklenen süre eşiğiyle aynı
inline constexpr double kConsistencyFactor = 1.5;  // oran 1/1,5 – 1,5 arası tutarlı

enum class Consistency {
    Consistent,         // iki yöntem birbirinin en fazla 1,5 katı
    AssignmentHigh,     // atanan > 1,5 × karşılaştırmalı: kaybın bir kısmı başka nedenden olabilir
    AssignmentLow,      // atanan < karşılaştırmalı / 1,5: hafif yavaşlamalar eşiğin altında kalıyor olabilir
    InsufficientData,   // gruplardan birinde 5'ten az deneme
    // Tampon 13 (S2): Sorunun kaybının çoğu, birlikte görüldüğü başka bir sorundan
    // AYRIŞTIRILAMADI (eşit bölmeyle bulundu). Bu durumda "hatalı grup" öteki sorunun etkisini
    // de taşır; karşılaştırma yorumlanamaz. AnalyticsService atar (compareIssueLoss değil).
    Inseparable
};

// Bir iş türündeki karşılaştırma.
struct ComparisonPart {
    std::string taskType;
    int cleanCount = 0;                   // hatasız (temiz) deneme
    int errorCount = 0;                   // bu sorunun hatasıyla tamamlanmış deneme
    std::optional<double> cleanMedian;    // dk
    std::optional<double> errorMedian;    // dk
    bool sufficient = false;              // iki grupta da en az 5 deneme
    bool stratified = false;              // Tampon 12b: büyüklük gruplarının içinde karşılaştırıldı
};

struct ComparativeCheck {
    std::vector<ComparisonPart> parts;    // sorunun görüldüğü iş türleri
    double comparativeMinutes = 0.0;      // Σ (hatalı medyan − hatasız medyan) × hatalı sayı (yeterli olanlar)
    double assignedMinutes = 0.0;         // soruna atanan ölçülmüş, ağırlıksız dakika
    std::optional<double> ratio;          // atanan / karşılaştırmalı (karşılaştırmalı > 0 ise)
    Consistency consistency = Consistency::InsufficientData;
};

// periodAttempts: Analiz dönemindeki denemeler (tek modül). assignedMeasuredMinutes: Bu
// soruna atanan ölçülmüş dakika (ModuleLossReport'tan).
// bandsByTaskType (Tampon 12b): İş türü başına büyüklük grupları (beklenen süreyle aynı).
// Hatalı denemelerin hepsinin büyüklüğü biliniyor ve her ilgili grupta en az 5 hatasız + 5
// hatalı varsa karşılaştırma grupların İÇİNDE yapılıp toplanır (büyük iş büyük işle); aksi
// hâlde iş türü genelinde (eski davranış). Boş verilirse hep eski davranış.
ComparativeCheck compareIssueLoss(const std::vector<const domain::TaskAttempt*>& periodAttempts,
                                  std::int64_t issueId, double assignedMeasuredMinutes,
                                  const domain::Assumptions& assumptions,
                                  const std::map<std::string, SizeBands>& bandsByTaskType = {});

} // namespace apppulse::application
