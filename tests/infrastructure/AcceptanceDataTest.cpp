// Kabul testi: data/import/kabul_testi (cevabı elle hesaplanmış, gürültüsüz veri).
// Beklenen değerlerin açıklaması: data/import/kabul_testi/BEKLENEN_SONUCLAR.md
//
// Veri: 1 Eylül – 30 Kasım 2026 (91 gün), HER GÜN aynı 21 deneme (hacim sabit -> yıl çarpanı
// tam 365/30). Varsayımlar demo varsayılanları: 300 TL/saat, eşik 1,33, ±0,10, OTOMATIK 0,9,
// ÇALIŞAN 0,6. Dönem = son tam ay = Kasım (30 gün).
//
//   Depo / mal_kabul (beklenen = temizlerin medyanı 15 dk, eşik 19,95):
//     6 temiz 15 dk · 2 "Barkod" 27 dk · 1 "Barkod|Bildirim" 27 dk · 2 "Bildirim" 15 dk
//     Barkod (A): 3/gün × 12 dk = 36 dk/gün -> Kasım 1.080 dk (ölçülen, OTOMATIK)
//     Bildirim (B): tek başına yavaş değil (etki 0) -> birlikte görülen denemenin kaybı A'ya (S2)
//   Satış / teklif_hazirlama (beklenen = 6×20 + 1×40'ın medyanı 20 dk, eşik 26,6):
//     6 temiz 20 dk · 1 olaysız 40 dk · 2 "Fiyat" 24 dk · 1 "Rapor" 50 dk BAŞKA_YOLDA + Excel 20
//     Olaysız yavaş: 20 dk/gün -> sınıflandırılmamış 600 dk
//     Fiyat (C): 24 < 26,6 -> ölçülen 0; karşılaştırmalı (24−20)×60 = 240 dk -> tahmin olarak (S3)
//     Rapor (D): 30 dk/gün, hata + kaçış olayına eşit: 15 dk × 0,9 + 15 dk × 0,6

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/CsvImport.h"
#include "infrastructure/CsvImporter.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;

namespace {

constexpr double kFactor = 365.0 / 30.0;   // yıl çarpanı (hacim sabit)
constexpr double kTl = 300.0 / 60.0;       // dakika başına TL

// Dönem (Kasım) ağırlıklı TL'leri, OTOMATIK 0,9 / ÇALIŞAN 0,6.
constexpr double kBarcodePeriod = 1080.0 * kTl * 0.9;                       // 4.860
constexpr double kPricePeriod = 240.0 * kTl * 0.9;                          // 1.080 (düzeltme)
constexpr double kReportPeriod = 30.0 * (15.0 * kTl * 0.9 + 15.0 * kTl * 0.6);   // 3.375
constexpr double kUnclassifiedPeriod = 600.0 * kTl * 0.9;                   // 2.700

class AcceptanceDataTest : public ::testing::Test {
protected:
    AcceptanceDataTest()
        : db_(createSchemaDatabase())
        , demo_(seedDemoScenario(db_))
    {
        const std::filesystem::path folder =
            std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "import" / "kabul_testi";
        const ImportData data = readImportFolder(folder);
        if (!data.ok()) {
            throw std::runtime_error("kabul testi verisi hatalı: " + data.errors.front().toString());
        }
        summary_ = importIntoDatabase(db_, data, "kabul_testi", demo_.organizationId);
    }

    DashboardData build(std::optional<std::int64_t> moduleId = std::nullopt)
    {
        const SqliteTaskAttemptRepository attempts(db_);
        const SqliteIssueRepository issues(db_);
        const SqliteStructureRepository structure(db_);
        const SqliteTaskBaselineRepository baselines(db_);
        const ManualBaselineCalculator manual(baselines);
        const MedianBaselineCalculator median;
        const FallbackBaselineCalculator baseline(manual, median);
        const TimeBasedCostCalculator cost;
        const AnalyticsService analytics(attempts, baseline, cost);
        const NetBenefitStrategy strategy;
        const ImprovementPlanner planner(strategy);
        const ScenarioAnalyzer scenarios(analytics);
        const SqliteInterventionRepository interventions(db_);
        const ImpactReportService impact(analytics, attempts, issues, interventions);
        const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
        const Assumptions assumptions = *SqliteAssumptionsRepository(db_).findByOrganization(summary_.organizationId);
        return dashboard.build(summary_.applicationId, moduleId, summary_.period.start, summary_.period.end,
                               assumptions);
    }

    static const DashboardRow& row(const DashboardData& data, const std::string& title)
    {
        const auto it = std::find_if(data.priorities.begin(), data.priorities.end(),
                                     [&](const DashboardRow& r) { return r.item.title == title; });
        if (it == data.priorities.end()) {
            throw std::runtime_error("satır yok: " + title);
        }
        return *it;
    }

    SqliteDatabase db_;
    DemoSummary demo_;
    ImportSummary summary_;
};

} // namespace

TEST_F(AcceptanceDataTest, ImportAndPeriod)
{
    EXPECT_EQ(1911u, summary_.attemptCount);   // 91 gün × 21
    EXPECT_EQ(2u, summary_.moduleCount);
    EXPECT_EQ(4u, summary_.issueCount);
    EXPECT_EQ(0u, summary_.defaultedIssueCount);
    EXPECT_EQ(DateTime(2026, 11, 1), summary_.period.start);
    EXPECT_EQ(DateTime(2026, 12, 1), summary_.period.end);
    EXPECT_TRUE(summary_.period.fullMonth);
}

TEST_F(AcceptanceDataTest, Cards)
{
    const DashboardData d = build();
    EXPECT_NEAR((kBarcodePeriod + kPricePeriod + kReportPeriod + kUnclassifiedPeriod) * kFactor,
                d.annualizedWeightedLossTl, 1e-6);                                          // 146.182,5
    EXPECT_NEAR(2820.0 / 60.0, d.periodLostHours, 1e-9);                                    // 47,0 saat
    EXPECT_NEAR(2580.0 / 2820.0, *d.measuredShare, 1e-9);                                   // %91
    EXPECT_NEAR(12015.0 / 14100.0, *d.weightedToRawRatio, 1e-9);                            // %85
    EXPECT_NEAR(kUnclassifiedPeriod * kFactor, d.unclassifiedAnnualizedLossTl, 1e-6);       // 32.850
    EXPECT_FALSE(d.leakage.has_value());                                                    // yatırım boş
    // Senaryo aralığı: OTOMATIK 0,8 / 1,0, ÇALIŞAN 0,5 / 0,7.
    EXPECT_NEAR(129027.5, d.annualLossRangeTl.pessimistic, 1e-6);
    EXPECT_NEAR(163337.5, d.annualLossRangeTl.optimistic, 1e-6);
    // Yıllık hacim sabit: mevsimsellik uyarısı yok, iki modül de 91 günlük geçmişten.
    ASSERT_EQ(2u, d.volumes.size());
    for (const ModuleVolume& m : d.volumes) {
        EXPECT_EQ(VolumeSource::PartialHistory, m.volume.source) << m.moduleName;
        EXPECT_NEAR(kFactor, m.volume.factor(), 1e-9) << m.moduleName;
        EXPECT_FALSE(m.volume.seasonalityWarning) << m.moduleName;
    }
}

TEST_F(AcceptanceDataTest, PriorityListOrderAndNumbers)
{
    const DashboardData d = build();
    ASSERT_EQ(4u, d.priorities.size());
    EXPECT_EQ("Rapor dışa aktarılamıyor", d.priorities[0].item.title);
    EXPECT_EQ("Barkod okuma hatası", d.priorities[1].item.title);
    EXPECT_EQ("Fiyat ekranı yavaş", d.priorities[2].item.title);
    EXPECT_EQ("Bildirim penceresi", d.priorities[3].item.title);

    const DashboardRow& report = row(d, "Rapor dışa aktarılamıyor");
    EXPECT_NEAR(41062.5, report.item.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(18743.75, report.item.score, 1e-6);            // 41.062,5 × 0,7 − 10.000
    EXPECT_NEAR(7793.75, report.netBenefitTl.pessimistic, 1e-6);
    EXPECT_NEAR(31883.75, report.netBenefitTl.optimistic, 1e-6);
    EXPECT_EQ(Robustness::Robust, report.robustness);
    EXPECT_NEAR(10000.0 / (41062.5 * 0.7 / 12.0), report.item.payback.months, 1e-9);   // 4,2 ay
    EXPECT_TRUE(report.item.recommended);

    const DashboardRow& barcode = row(d, "Barkod okuma hatası");
    EXPECT_NEAR(59130.0, barcode.item.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(15478.0, barcode.item.score, 1e-6);            // 59.130 × 0,6 − 20.000
    EXPECT_NEAR(1024.0, barcode.netBenefitTl.pessimistic, 1e-6);
    EXPECT_NEAR(32560.0, barcode.netBenefitTl.optimistic, 1e-6);
    EXPECT_EQ(Robustness::Robust, barcode.robustness);
    EXPECT_NEAR(20000.0 / (59130.0 * 0.6 / 12.0), barcode.item.payback.months, 1e-9);  // 6,8 ay
    EXPECT_TRUE(barcode.item.recommended);
    EXPECT_FALSE(barcode.lossUnseparated);                     // S2: B'nin etkisi biliniyor (0)

    const DashboardRow& price = row(d, "Fiyat ekranı yavaş");
    EXPECT_NEAR(13140.0, price.item.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(570.0, price.item.score, 1e-6);                // 13.140 × 0,5 − 6.000
    EXPECT_NEAR(-2496.0, price.netBenefitTl.pessimistic, 1e-6);
    EXPECT_NEAR(4220.0, price.netBenefitTl.optimistic, 1e-6);
    EXPECT_EQ(Robustness::AssumptionDependent, price.robustness);
    EXPECT_NEAR(6000.0 / (13140.0 * 0.5 / 12.0), price.item.payback.months, 1e-9);     // 11,0 ay
    EXPECT_TRUE(price.item.recommended);
    EXPECT_NEAR(13140.0, price.comparativeAdjustmentAnnualTl, 1e-6);   // S3: tamamı düzeltmeden
    EXPECT_EQ("Karşılaştırmalı tahminle düzeltildi (+13.140 TL/yıl)", rowWarningText(price));

    const DashboardRow& popup = row(d, "Bildirim penceresi");
    EXPECT_DOUBLE_EQ(0.0, popup.item.annualizedWeightedLossTl);   // S2: etkisiz sorun pay almaz
    EXPECT_NEAR(-2000.0, popup.item.score, 1e-6);
    EXPECT_EQ(Robustness::NotProfitable, popup.robustness);
    EXPECT_EQ(PaybackKind::Never, popup.item.payback.kind);
    EXPECT_FALSE(popup.item.recommended);
    EXPECT_DOUBLE_EQ(0.0, popup.comparativeAdjustmentAnnualTl);   // S3 düzeltmesi YANLIŞLIKLA uygulanmadı
}

TEST_F(AcceptanceDataTest, ComparativeCheckLabels)
{
    const DashboardData d = build();
    EXPECT_EQ(Consistency::Consistent, row(d, "Barkod okuma hatası").comparative.consistency);
    EXPECT_NEAR(1.0, *row(d, "Barkod okuma hatası").comparative.ratio, 1e-9);
    EXPECT_EQ(Consistency::Consistent, row(d, "Rapor dışa aktarılamıyor").comparative.consistency);
    EXPECT_NEAR(1.0, *row(d, "Rapor dışa aktarılamıyor").comparative.ratio, 1e-9);
    // Fiyat: düzeltme ÖNCESİ sonuç gösterilir (atanan 0 / karşılaştırmalı 240).
    const ComparativeCheck& price = row(d, "Fiyat ekranı yavaş").comparative;
    EXPECT_EQ(Consistency::AssignmentLow, price.consistency);
    EXPECT_DOUBLE_EQ(0.0, *price.ratio);
    EXPECT_DOUBLE_EQ(240.0, price.comparativeMinutes);
}

TEST_F(AcceptanceDataTest, RootCausesAndModuleFilter)
{
    const DashboardData d = build();
    ASSERT_TRUE(d.nonTechnicalShare.has_value());
    EXPECT_NEAR(41062.5 / 113332.5, *d.nonTechnicalShare, 1e-9);   // %36
    const auto technical = std::find_if(d.lossByRootCause.begin(), d.lossByRootCause.end(),
                                        [](const RootCauseLoss& r) { return r.rootCause == RootCause::TeknikHata; });
    ASSERT_NE(d.lossByRootCause.end(), technical);
    EXPECT_NEAR(72270.0, technical->annualizedWeightedLossTl, 1e-6);   // Barkod + Fiyat
    EXPECT_EQ(2u, technical->issueCount);

    // Modül filtresi: Depo yalnızca Barkod + Bildirim; yıllık 59.130.
    const DashboardData depo = build(d.volumes.front().moduleId);
    EXPECT_EQ("Depo", d.volumes.front().moduleName);
    EXPECT_EQ(2u, depo.priorities.size());
    EXPECT_NEAR(59130.0, depo.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(4015.0, depo.volumes.front().volume.annualAttempts, 1e-9);   // 11 iş/gün × 365

    // Satış: Fiyat + Rapor + sınıflandırılmamış = 13.140 + 41.062,5 + 32.850.
    const DashboardData sales = build(d.volumes.back().moduleId);
    EXPECT_EQ("Satış", d.volumes.back().moduleName);
    EXPECT_EQ(2u, sales.priorities.size());
    EXPECT_NEAR(87052.5, sales.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(3650.0, sales.volumes.front().volume.annualAttempts, 1e-9);   // 10 iş/gün × 365
}

TEST_F(AcceptanceDataTest, WhereIsTheLossPlaces)
{
    // Tampon 18d "Nerede kaybediliyor?": Satış / teklif_hazirlama 87.052,5 (%59,6; Fiyat düzeltmesi,
    // Rapor ve sınıflandırılmamış dahil), Depo / mal_kabul 59.130 (%40,4; yalnızca Barkod — etkisiz
    // Bildirim pay almaz). Toplam = yıllık kayıp.
    const DashboardData d = build();
    ASSERT_EQ(2u, d.lossByPlace.size());
    const PlaceLoss& sales = d.lossByPlace[0];
    EXPECT_EQ("Satış", sales.moduleName);
    EXPECT_EQ("teklif_hazirlama", sales.taskType);
    EXPECT_NEAR(87052.5, sales.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(87052.5 / 146182.5, *sales.share, 1e-9);
    EXPECT_EQ(300, sales.attemptCount);                     // 10/gün × 30
    EXPECT_NEAR(240.0 + 900.0 + 600.0, sales.periodLostMinutes, 1e-9);
    EXPECT_EQ((std::vector<std::string>{"Fiyat ekranı yavaş", "Rapor dışa aktarılamıyor"}),
              std::vector<std::string>(sales.issueTitles.begin(), sales.issueTitles.end()));
    const PlaceLoss& depot = d.lossByPlace[1];
    EXPECT_EQ("mal_kabul", depot.taskType);
    EXPECT_NEAR(59130.0, depot.annualizedWeightedLossTl, 1e-6);
    EXPECT_EQ(330, depot.attemptCount);                     // 11/gün × 30
    EXPECT_EQ(std::vector<std::string>{"Barkod okuma hatası"}, depot.issueTitles);
}

// Tampon 19a: Genel bakışın eğilim verisi. Kabul verisi 1 Eylül – 30 Kasım, her gün 21 deneme.
TEST_F(AcceptanceDataTest, TrendWeeksAndPreviousMonth)
{
    const SqliteTaskAttemptRepository attempts(db_);
    const SqliteIssueRepository issues(db_);
    const SqliteStructureRepository structure(db_);
    const SqliteTaskBaselineRepository baselines(db_);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ScenarioAnalyzer scenarios(analytics);
    const SqliteInterventionRepository interventions(db_);
    const ImpactReportService impact(analytics, attempts, issues, interventions);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db_).findByOrganization(summary_.organizationId);

    const DashboardTrend trend = dashboard.buildTrend(summary_.applicationId, std::nullopt, summary_.period.start,
                                                      summary_.period.end, assumptions);
    ASSERT_EQ(8u, trend.weeks.size());
    EXPECT_EQ(summary_.period.end, trend.weeks.back().start.plusMinutes(7 * 24 * 60));
    int attemptsInWeeks = 0;
    for (std::size_t i = 0; i < trend.weeks.size(); ++i) {
        EXPECT_EQ(7 * 21, trend.weeks[i].attemptCount) << i;   // 8 haftanın hepsi veri içinde
        attemptsInWeeks += trend.weeks[i].attemptCount;
        if (i > 0) {
            EXPECT_LT(trend.weeks[i - 1].start, trend.weeks[i].start);
        }
    }
    EXPECT_EQ(56 * 21, attemptsInWeeks);

    // Dönem tam ay (Kasım) -> önceki dönem Ekim; rakamlar Ekim için build() ile aynı.
    const DashboardData october = dashboard.build(summary_.applicationId, std::nullopt, DateTime(2026, 10, 1),
                                                  DateTime(2026, 11, 1), assumptions);
    ASSERT_TRUE(trend.previousAnnualLossTl.has_value());
    EXPECT_NEAR(october.annualizedWeightedLossTl, *trend.previousAnnualLossTl, 1e-6);
    EXPECT_NEAR(october.periodLostHours, *trend.previousLostHours, 1e-9);

    // Tam ay değilse: hemen önceki aynı uzunlukta dönem (8–15 Kasım -> 1–8 Kasım).
    const DashboardTrend week = dashboard.buildTrend(summary_.applicationId, std::nullopt, DateTime(2026, 11, 8),
                                                     DateTime(2026, 11, 15), assumptions, 1);
    const DashboardData firstWeek = dashboard.build(summary_.applicationId, std::nullopt, DateTime(2026, 11, 1),
                                                    DateTime(2026, 11, 8), assumptions);
    ASSERT_TRUE(week.previousLostHours.has_value());
    EXPECT_NEAR(firstWeek.periodLostHours, *week.previousLostHours, 1e-9);

    // Verinin başlamasından önceki dönem: karşılaştırma uydurulmaz.
    const DashboardTrend early = dashboard.buildTrend(summary_.applicationId, std::nullopt, DateTime(2026, 9, 1),
                                                      DateTime(2026, 10, 1), assumptions);
    EXPECT_FALSE(early.previousAnnualLossTl.has_value());
    EXPECT_EQ(0, early.weeks.front().attemptCount);
}
