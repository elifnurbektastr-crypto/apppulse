#pragma once
// -----------------------------------------------------------------------------
// ModuleLossReport - bir modülün belirli bir dönemdeki kayıp raporu
// -----------------------------------------------------------------------------
// AnalyticsService'in çıktısı. Panel ve önceliklendirme (5c) bunu kullanacak.
//
// Şeffaflık ilkesi (Bölüm 7.8, Bölüm 12): Rapor yalnızca "toplam X TL" demez;
//   - ölçüme ve tahmine dayanan dakikaları AYRI,
//   - ağırlıksız ve güven ağırlıklı TL'yi AYRI,
//   - hangi iş türü için hangi beklenen sürenin kullanıldığını,
//   - kaç denemenin aykırı diye dışarıda bırakıldığını
// gösterir. Böylece her rakamın nereden geldiği sorgulanabilir.
//
// Neden çoğunlukla "struct"? Bunlar davranışı olmayan, hesaplanmış sonuç
// paketleri (veri taşıyıcı). Doğrulanacak bir kural yok; alanların public
// olması okumayı kolaylaştırır.

#include "application/AnnualVolume.h"
#include "application/ComparativeCheck.h"
#include "domain/DateTime.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace apppulse::application {

struct LossTotals {
    double measuredMinutes = 0.0;            // ölçüme dayanan kayıp
    double estimatedMinutes = 0.0;           // yedek tahmine dayanan kayıp
    double costTl = 0.0;                     // ağırlıksız TL (dönem içi)
    double weightedCostTl = 0.0;             // güven ağırlıklı TL (dönem içi)
    double annualizedWeightedCostTl = 0.0;   // ağırlıklı TL × yıllık hacim çarpanı (Tampon 14)
    // Tampon 13 (S2): ölçülen dakikaların, birlikte görülen sorunlar ayrıştırılamadığı için
    // EŞİT bölmeyle bulunan kısmı (measuredMinutes'ın içinde).
    double unseparatedMinutes = 0.0;
    // Tampon 15 (S3): Karşılaştırmalı kontrol "atama düşük" dediği için eklenen fark
    // (karşılaştırmalı tahmin − atanan ölçülmüş dk). estimatedMinutes'ın İÇİNDE (tahmindir, ölçüm değil).
    double comparativeAdjustmentMinutes = 0.0;
    double comparativeAdjustmentWeightedTl = 0.0;     // bu dakikaların ağırlıklı TL'si (dönem)
    double comparativeAdjustmentAnnualTl = 0.0;       // aynı, yıllık (panel uyarısındaki "+X TL/yıl")

    double totalMinutes() const { return measuredMinutes + estimatedMinutes; }

    // Karar 4: Ölçülen kaybın yarısından fazlası eşit bölmeyle bulunduysa sorunun kaybı
    // "ayrıştırılamadı (birlikte görülüyor)" sayılır. Neden yarı? Küçük bir kısmı eşit bölmeyle
    // gelen bir sorunun rakamı hâlâ büyük ölçüde kendi tek başına etkisine dayanır.
    bool mostlyUnseparated() const { return unseparatedMinutes > 0.5 * measuredMinutes; }
};

struct IssueLoss {
    std::int64_t issueId = 0;
    LossTotals totals;
    // Tampon 9 (Bölüm 7.3): Atamanın karşılaştırmalı kontrolü (düzeltme öncesi sonucu). "Atama düşük"
    // ise fark totals'a tahmin olarak eklenmiştir (Tampon 15); diğer etiketler yalnızca gösterge.
    ComparativeCheck comparative;
};

// Tampon 18d ("Nerede kaybediliyor?"): Kaybın gerçekleştiği iş türü (ekran / süreç). Sınıflandırılmamış
// kayıp da dahildir (nedeni bilinmese de YERİ bellidir). Tüm iş türlerinin toplamı = report.total.
struct TaskTypeLoss {
    std::string taskType;
    int attemptCount = 0;               // dönemde bu iş türünde başlayan denemeler
    LossTotals totals;
    std::set<std::int64_t> issueIds;    // bu iş türünde kayıp payı alan sorunlar
};

// Raporda kullanılan beklenen süre; boşsa o iş türü için baseline yok (tahmin kullanıldı).
struct BaselineUsed {
    std::string taskType;
    std::optional<double> expectedMinutes;
};

struct ModuleLossReport {
    // DateTime'ın varsayılan kurucusu yok (geçersiz bir tarih oluşturulamaz);
    // bu yüzden rapor da dönem bilgisiyle oluşturulmak zorunda.
    // Parametre adları üye adlarından farklı: Aynı olsaydı derleyici "parametre
    // üyeyi gizliyor" uyarısı verirdi (C4458) ve hangisinin kastedildiği karışırdı.
    ModuleLossReport(std::int64_t forModule, domain::DateTime start, domain::DateTime end)
        : moduleId(forModule)
        , periodStart(start)
        , periodEnd(end)
    {
    }

    std::int64_t moduleId;
    domain::DateTime periodStart;   // dahil
    domain::DateTime periodEnd;     // hariç
    double periodDays = 0.0;

    int attemptCount = 0;            // dönemde başlayan denemeler
    int slowAttemptCount = 0;        // ölçümle yavaş bulunanlar
    int estimatedAttemptCount = 0;   // yedek tahminle değerlendirilenler
    int outlierCount = 0;            // aykırı diye dışarıda bırakılanlar

    LossTotals total;
    LossTotals unclassified;         // sorunu belli olmayan kayıp
    std::vector<IssueLoss> issues;   // ağırlıklı TL'ye göre BÜYÜKTEN küçüğe ("en pahalı" önce)
    std::vector<BaselineUsed> baselines;
    std::vector<TaskTypeLoss> byTaskType;   // Tampon 18d: yıllık ağırlıklı kayba göre büyükten küçüğe

    // Tampon 14 (S4): Yıla çevirmede kullanılan hacim ve kaynağı; girdi de saklanır ki aynı
    // dönemin başka senaryoları (kötümser/iyimser) AYNI hacimle hesaplansın.
    AnnualVolume volume;
    AnnualizationInput annualization;
};

} // namespace apppulse::application
