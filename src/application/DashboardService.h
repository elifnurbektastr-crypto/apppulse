#pragma once
// -----------------------------------------------------------------------------
// DashboardService - panelin gösterdiği her şeyi Qt'siz hesaplayan servis
// -----------------------------------------------------------------------------
// Onaylanan karar 1 (adım 7): Hesap mantığı Qt'ye girmez. Panel (ui) yalnızca
// bu servisin ürettiği DashboardData'yı ekrana yazar. Böylece:
//   - panelin rakamları Qt olmadan test edilir,
//   - konsol demosu ve panel AYNI rakamları üretir (tek kaynak),
//   - Bölüm 5: "ui, application'ı kullanır" kuralı korunur.
//
// Birleştirdiği parçalar: AnalyticsService (modül raporu) + ImprovementPlanner
// (modül planı) + depolar (modül listesi, sorunlar). Ürettiği:
//   - göstergeler: yıllık kayıp, dönem kaybı (saat), veri güvenilirliği,
//     sınıflandırılmamış kayıp
//   - şirket geneli (ya da tek modül) öncelik listesi
//   - tüm açık sorunlar yıllık kayba göre (önceden "en pahalı 3")
//   - kök nedene göre kayıp dağılımı ve teknik olmayan kayıp payı (İş birimi 2)
//   - üç senaryolu kayıp ve net fayda aralıkları, sağlamlık etiketi (İş birimi 3)
//   - yatırım sızıntısı oranı ve aralığı (İş birimi 5)
//   - uygulanan iyileştirmelerin önce/sonra etkisi (Tampon; ImpactReportService)

#include "application/AnalyticsService.h"
#include "application/ImpactReportService.h"
#include "application/ImprovementPlanner.h"
#include "application/ScenarioAnalyzer.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"
#include "domain/IIssueRepository.h"
#include "domain/IStructureRepository.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

struct DashboardRow {
    std::int64_t moduleId = 0;
    std::string moduleName;
    ImprovementRecommendation item;

    // İş birimi 3: üç senaryo (item.score == netBenefitTl.expected) ve sağlamlık etiketi.
    ScenarioValues annualLossTl;
    ScenarioValues netBenefitTl;
    Robustness robustness = Robustness::NotProfitable;
    ScenarioPayback payback;   // İş birimi 4 (payback.expected == item.payback)
    ComparativeCheck comparative;   // Tampon 9: atamanın karşılaştırmalı kontrolü (gösterge)
    // Tampon 13 (S2, karar 4): Kaybın yarıdan fazlası, birlikte görülen başka bir sorundan
    // ayrıştırılamadı (eşit bölündü). Rakam ve öneri bu yüzden güvenilmez olabilir.
    bool lossUnseparated = false;
    // Tampon 15 (S3): Karşılaştırmalı kontrol "atama düşük" dediği için yıllık kayba eklenen
    // tahmin (ağırlıklı TL/yıl). 0 = düzeltme yok.
    double comparativeAdjustmentAnnualTl = 0.0;
};

// Bir öncelik satırının uyarıları (panelde ve CSV'de "Uyarı" sütunu; aynı metin iki yerde).
// Boş liste = uyarı yok. Qt'siz olduğu için test edilebilir.
// Tampon 21d: Kararın dayandığı veri miktarı. Gözlem = dönemde bu sorunun görüldüğü deneme sayısı.
// Az gözleme dayanan karar, binlerce kayda dayanan kararla aynı güvenle gösterilmemeli (değerlendirme, madde 7).
// Eşikler: < 10 yetersiz, 10–29 sınırlı, >= 30 yeterli (docs/VARSAYIMLAR.md). Karar DEĞİŞMEZ; uyarı eklenir.
enum class EvidenceLevel { Insufficient, Limited, Sufficient };
inline constexpr int kInsufficientEvidenceBelow = 10;
inline constexpr int kSufficientEvidenceFrom = 30;
struct Evidence {
    int observations = 0;
    EvidenceLevel level = EvidenceLevel::Insufficient;
};
Evidence evidenceFor(const DashboardRow& row);

std::vector<std::string> rowWarnings(const DashboardRow& row);
std::string rowWarningText(const DashboardRow& row);   // uyarılar "; " ile birleşik

// Öncelik listesinin sıralama ölçütü (İş birimi 4, karar 4). "Önerilir" etiketinin
// anlamı ölçütten bağımsızdır (her zaman ilk yıl net fayda > 0).
enum class PriorityOrder {
    NetBenefit,   // ilk yıl net fayda, büyükten küçüğe (varsayılan)
    Payback       // geri ödeme süresi, kısadan uzuna; hiç geri ödenmeyen en sonda
};

// İş birimi 2: Kayıp hangi tür nedenden geliyor?
struct RootCauseLoss {
    domain::RootCause rootCause = domain::RootCause::TeknikHata;
    double annualizedWeightedLossTl = 0.0;
    std::optional<double> share;   // sınıflandırılmış kayıp içindeki payı (kayıp yoksa boş)
    std::size_t issueCount = 0;    // plandaki (çözülmemiş) sorun sayısı
    RecommendedAction action;
};

// Tampon 18d: "Nerede kaybediliyor?" - modül + iş türü (ekran / süreç) başına kayıp. Kişi yok.
struct PlaceLoss {
    std::int64_t moduleId = 0;
    std::string moduleName;
    std::string taskType;
    int attemptCount = 0;                 // dönemde
    double periodLostMinutes = 0.0;       // ölçülen + tahmini (dönem)
    double annualizedWeightedLossTl = 0.0;
    std::optional<double> share;          // toplam yıllık kayıp içindeki payı
    std::vector<std::string> issueTitles; // bu yerde kayıp payı alan sorunlar
};

struct ModuleVolume {
    std::int64_t moduleId = 0;
    std::string moduleName;
    AnnualVolume volume;
};

struct DashboardData {
    // Tampon 16b: Öncelik listesinin hangi ölçüte göre sıralandığı (panelde sıralama oku için).
    PriorityOrder order = PriorityOrder::NetBenefit;

    // Göstergeler (seçili modüller toplamı)
    double annualizedWeightedLossTl = 0.0;
    ScenarioValues annualLossRangeTl;                // İş birimi 3: kötümser / beklenen / iyimser
    double periodLostHours = 0.0;                    // ölçüm + tahmin, dönem içi
    std::optional<double> weightedToRawRatio;        // ağırlıklı TL / ağırlıksız TL (kayıp yoksa boş)
    std::optional<double> measuredShare;             // ölçüme dayanan dakika / toplam dakika
    double unclassifiedAnnualizedLossTl = 0.0;
    // Tampon 20a: Dönem içinde kayıp alan ama artık çözülmüş (plana girmeyen) sorunların yıllık kaybı.
    // Toplam = kök neden dilimleri + sınıflandırılmamış + bu. (Önceden hiçbir dilimde görünmüyordu.)
    double resolvedAnnualizedLossTl = 0.0;
    // Tampon 20a (hesap şeffaflığı): dönem içi TL, yıllıklandırmadan önce.
    double periodRawLossTl = 0.0;        // dakika × saatlik maliyet
    double periodWeightedLossTl = 0.0;   // güven katsayılarıyla ağırlıklı

    std::vector<DashboardRow> priorities;            // öncelik sırasında
    std::vector<DashboardRow> issuesByLoss;          // tüm açık sorunlar, yıllık kayba göre (büyükten küçüğe)

    // Dört kök nedenin HEPSİ (kaybı 0 olsa da), yıllık kayba göre büyükten küçüğe.
    // Pay, SINIFLANDIRILMIŞ kayba (sorunlara atanmış kayıp) göredir; sorunu belirsiz
    // kaybın nedeni bilinmediği için paya katılmaz.
    std::vector<RootCauseLoss> lossByRootCause;
    std::optional<double> nonTechnicalShare;         // "kaybın %X'i teknik değil"

    // İş birimi 5: yatırım sızıntısı. Yatırım girilmemişse (ya da 0) leakage BOŞ.
    // Modül filtresi seçiliyse oran = o modülün kaybı / uygulama yatırımı, yani modülün
    // sızıntıya KATKISI (modüllerin katkıları toplanınca uygulama geneli çıkar).
    std::optional<double> investmentTl;
    std::optional<ScenarioValues> leakage;           // kötümser / beklenen / iyimser oran
    bool leakageIsModuleContribution = false;

    // Tampon: Seçili modüllerde uygulanmış iyileştirmelerin önce/sonra etkisi (tarih sırasıyla).
    std::vector<InterventionImpact> interventions;

    // Tampon 14 (S4): Her seçili modülün yıla çevirmede kullandığı iş hacmi.
    std::vector<ModuleVolume> volumes;

    // Tampon 18d: Yerler (modül × iş türü), yıllık kayba göre büyükten küçüğe. Toplamları = yıllık kayıp.
    std::vector<PlaceLoss> lossByPlace;
};

// Yıllık kayıp kartının hacim notu (Qt'siz, test edilebilir). Tek modül: hacim ve kaynağı;
// birden çok modül: kaç modülde dönem tipik olmayabilir. Mevsimsellik uyarısı varsa başında "⚠".
std::string annualVolumeNote(const std::vector<ModuleVolume>& volumes);

// Tampon 20a: "Bu rakam nasıl hesaplandı?" Yıllık kaybın adım adım dökümü (panel ve test aynı kaynaktan).
//   dönem kaybı (dk) ÷ 60 × saatlik maliyet = ağırlıksız TL
//   × güven ağırlığı (ağırlıklı ÷ ağırlıksız) = ağırlıklı TL (dönem)
//   × yıllık hacim çarpanı (yıllık iş ÷ dönemdeki iş; modül başına, burada ortalaması) = yıllık kayıp
struct LossBreakdown {
    double lostMinutes = 0.0;
    double hourlyCostTl = 0.0;
    double rawTl = 0.0;
    std::optional<double> weightRatio;    // kayıp yoksa boş
    double weightedTl = 0.0;
    std::optional<double> annualFactor;   // dönem kaybı yoksa boş
    double annualTl = 0.0;
};
LossBreakdown explainAnnualLoss(const DashboardData& data, const domain::Assumptions& assumptions);

// Tampon 19a: Genel bakış ekranının eğilim verisi (kartlardaki küçük grafikler, "geçen aya göre").
// Hesap build() ile AYNI kayıp kurallarıdır (AnalyticsService); yalnızca dönem farklıdır.
struct TrendWeek {
    domain::DateTime start;            // haftanın başı (dahil); bitiş = start + 7 gün (hariç)
    int attemptCount = 0;              // haftada başlayan denemeler (0: o hafta veri yok)
    double lostHours = 0.0;            // ölçülen + tahmini kayıp süre
    double weightedLossTl = 0.0;       // güven ağırlıklı TL (o hafta, yıllıklandırılmamış)
};

struct DashboardTrend {
    std::vector<TrendWeek> weeks;      // eskiden yeniye; son hafta dönem sonunda biter
    // Önceki dönem: dönem tam bir takvim ayıysa önceki ay, değilse hemen önceki aynı uzunlukta dönem.
    // O dönemde hiç deneme yoksa değerler BOŞ (karşılaştırma uydurulmaz).
    std::optional<double> previousAnnualLossTl;
    std::optional<double> previousLostHours;
};

class DashboardService {
public:

    // Bağımlılıklara sahip değil (referans); onlar servisten uzun yaşamalı.
    DashboardService(const AnalyticsService& analytics, const ImprovementPlanner& planner,
                     const ScenarioAnalyzer& scenarios, const ImpactReportService& impact,
                     const domain::IStructureRepository& structure, const domain::IIssueRepository& issues);

    // Uygulamanın modülleri (panelin modül seçimi için).
    std::vector<domain::Module> modules(std::int64_t applicationId) const;

    // moduleId boşsa uygulamanın TÜM modülleri; doluysa yalnızca o modül.
    DashboardData build(std::int64_t applicationId, std::optional<std::int64_t> moduleId,
                        const domain::DateTime& periodStart, const domain::DateTime& periodEnd,
                        const domain::Assumptions& assumptions,
                        PriorityOrder order = PriorityOrder::NetBenefit) const;

    // Tampon 19a: Son `weekCount` hafta (dönem sonuna kadar) ve önceki dönemin özeti.
    // Neden ayrı fonksiyon (build'e eklenmedi)? build() her filtre/sıralama değişikliğinde çalışır ve
    // testleri tek dönemi denetler; eğilim ek dönemler analiz ettiği için yalnızca gerektiğinde istenir.
    DashboardTrend buildTrend(std::int64_t applicationId, std::optional<std::int64_t> moduleId,
                              const domain::DateTime& periodStart, const domain::DateTime& periodEnd,
                              const domain::Assumptions& assumptions, int weekCount = 8) const;

private:
    const AnalyticsService& analytics_;
    const ImprovementPlanner& planner_;
    const ScenarioAnalyzer& scenarios_;
    const ImpactReportService& impact_;
    const domain::IStructureRepository& structure_;
    const domain::IIssueRepository& issues_;
};

} // namespace apppulse::application
