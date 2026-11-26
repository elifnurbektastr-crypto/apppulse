// DashboardService testleri: Panelin gösterdiği rakamlar, Qt ve veritabanı
// OLMADAN, sahte depolarla doğrulanıyor.
//
// Elle hesaplanmış senaryo (300 TL/saat, 30 gün, yıllık çarpan 365/30):
//   Modül 1 "Stok":
//     a) 30 dk, beklenen 12 -> ölçüm 18 dk: sürtünme #1 (OTOMATIK) 9 dk + kaçış #1 (CALISAN) 9 dk
//        ağırlıksız 90 TL; ağırlıklı 40,5 + 27 = 67,5 TL
//     b) 22 dk olaysız -> ölçüm 10 dk sınıfsız (OTOMATIK): ağırlıksız 50, ağırlıklı 45
//   Modül 2 "Fatura":
//     c) fatura (baseline yok) -> tahmin 2 × 5 = 10 dk, sorun #2: ağırlıksız 50, ağırlıklı 45
//   Sorunlar: #1 (M1, teknik hata, oran 0,5, maliyet 100),
//             #2 (M2, kullanım zorluğu, oran 0,5, maliyet 0),
//             #3 (M2, teknik hata, kaybı yok, maliyet 50), #4 (M1, ÇÖZÜLDÜ -> listede yok)
//   Kök nedene göre (yıllık): teknik 821,25 (2 sorun), kullanım 547,5 (1 sorun)
//     -> sınıflandırılmış toplam 1.368,75; teknik olmayan pay = 547,5 / 1.368,75 = 0,4
//
//   Toplam ağırlıklı 157,5 -> yıllık 1.916,25 | ağırlıksız 190 | dakika 38 (ölçüm 28)
//   Yıllık: #1 = 821,25  #2 = 547,5  sınıfsız = 547,5
//   Net fayda: #1 = 821,25×0,5−100 = 310,625   #2 = 273,75   #3 = −50

#include "application/DashboardService.h"

#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "support/AttemptFactory.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::testing;

namespace {

constexpr std::int64_t kApp = 1;
const DateTime kStart = DateTime(2026, 11, 1);
const DateTime kEnd = DateTime(2026, 12, 1);
const Assumptions kAssumptions(300.0);

std::vector<TaskAttempt> scenarioAttempts()
{
    std::vector<TaskAttempt> attempts;

    TaskAttempt a = makeAttempt(30.0, TaskOutcome::BaskaYoldaTamamlandi, 1);
    addScenarioEvents(a);
    a.events()[0]->setIssueId(1);
    a.events()[1]->setIssueId(1);
    attempts.push_back(std::move(a));

    attempts.push_back(makeAttempt(22.0, TaskOutcome::SistemdeTamamlandi, 1));

    TaskAttempt c = makeAttempt(20.0, TaskOutcome::SistemdeTamamlandi, 2, "fatura");
    auto friction = std::make_unique<FrictionEvent>(kTestStart, DataSource::Otomatik, FrictionKind::Tekrar, 1, 2);
    friction->setIssueId(2);
    c.addEvent(std::move(friction));
    attempts.push_back(std::move(c));
    return attempts;
}

// Uygulama (id = kApp); yatırım tutarı İş birimi 5 testleri için 10.000 TL.
Application makeApplication(std::optional<double> investment)
{
    Application application(1, "ERP", investment);
    application.setId(kApp);
    return application;
}

Module makeModule(std::int64_t id, const std::string& name)
{
    Module module(kApp, name);
    module.setId(id);
    return module;
}

Issue makeIssue(std::int64_t id, std::int64_t moduleId, const std::string& title, double cost,
                IssueStatus status = IssueStatus::Acik, RootCause cause = RootCause::TeknikHata)
{
    Issue issue(moduleId, title, "genel", cause);
    issue.setSolutionCost(cost);
    issue.setStatus(status);
    issue.setId(id);
    return issue;
}

// Testlerin ortak kurulumu: tüm bağımlılıklar sahte ya da saf hesaplayıcı.
struct Fixture {
    FakeTaskAttemptRepository attempts{scenarioAttempts};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    TimeBasedCostCalculator cost;
    AnalyticsService analytics{attempts, baseline, cost};
    NetBenefitStrategy strategy;
    ImprovementPlanner planner{strategy};
    ScenarioAnalyzer scenarios{analytics};
    FakeStructureRepository structure{{makeModule(1, "Stok"), makeModule(2, "Fatura")}, {makeApplication(10'000.0)}};
    FakeInterventionRepository interventions;
    FakeIssueRepository issues{{makeIssue(1, 1, "Zaman aşımı", 100.0),
                                makeIssue(2, 2, "Karmaşık ekran", 0.0, IssueStatus::Acik, RootCause::KullanimZorlugu),
                                makeIssue(3, 2, "Sessiz sorun", 50.0),
                                makeIssue(4, 1, "Eski sorun", 10.0, IssueStatus::Cozuldu)}};
    ImpactReportService impact{analytics, attempts, issues, interventions};
    DashboardService dashboard{analytics, planner, scenarios, impact, structure, issues};
};

} // namespace

TEST(DashboardServiceTest, IndicatorsForAllModules)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    EXPECT_DOUBLE_EQ(1916.25, data.annualizedWeightedLossTl);
    EXPECT_DOUBLE_EQ(38.0 / 60.0, data.periodLostHours);
    ASSERT_TRUE(data.weightedToRawRatio.has_value());
    EXPECT_DOUBLE_EQ(157.5 / 190.0, *data.weightedToRawRatio);   // güven katsayılarıyla indirim
    ASSERT_TRUE(data.measuredShare.has_value());
    EXPECT_DOUBLE_EQ(28.0 / 38.0, *data.measuredShare);          // ölçüme dayanan pay
    EXPECT_DOUBLE_EQ(547.5, data.unclassifiedAnnualizedLossTl);
}

TEST(DashboardServiceTest, CompanyWidePrioritiesAcrossModules)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    ASSERT_EQ(3u, data.priorities.size());               // #4 çözüldü, listede yok
    EXPECT_EQ(1, data.priorities[0].item.issueId);
    EXPECT_EQ("Stok", data.priorities[0].moduleName);
    EXPECT_DOUBLE_EQ(310.625, data.priorities[0].item.score);
    EXPECT_EQ(2, data.priorities[1].item.issueId);
    EXPECT_EQ("Fatura", data.priorities[1].moduleName);
    EXPECT_TRUE(data.priorities[1].item.solutionCostMissing);
    EXPECT_EQ(3, data.priorities[2].item.issueId);
    EXPECT_FALSE(data.priorities[2].item.recommended);
}

TEST(DashboardServiceTest, IssuesByLossListsAllOpenIssuesByAnnualLoss)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    ASSERT_EQ(3u, data.issuesByLoss.size());             // tüm açık sorunlar (#4 çözüldü)
    EXPECT_EQ(1, data.issuesByLoss[0].item.issueId);     // 821,25
    EXPECT_EQ(2, data.issuesByLoss[1].item.issueId);     // 547,5
    EXPECT_EQ(3, data.issuesByLoss[2].item.issueId);     // kaybı yok: en sonda
    EXPECT_DOUBLE_EQ(0.0, data.issuesByLoss[2].item.annualizedWeightedLossTl);
}

TEST(DashboardServiceTest, ModuleFilterLimitsEverything)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::int64_t{2}, kStart, kEnd, kAssumptions);

    EXPECT_DOUBLE_EQ(547.5, data.annualizedWeightedLossTl);
    EXPECT_DOUBLE_EQ(0.0, data.unclassifiedAnnualizedLossTl);
    ASSERT_EQ(2u, data.priorities.size());
    for (const DashboardRow& row : data.priorities) {
        EXPECT_EQ(2, row.moduleId);
    }
    ASSERT_TRUE(data.measuredShare.has_value());
    EXPECT_DOUBLE_EQ(0.0, *data.measuredShare);          // Fatura'da tüm kayıp tahmin
}

TEST(DashboardServiceTest, NoLossMeansNoRatios)
{
    // Kayıp yoksa oranlar tanımsızdır (0/0); "0" göstermek yanıltıcı olurdu.
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, DateTime(2025, 1, 1),
                                                 DateTime(2025, 2, 1), kAssumptions);
    EXPECT_FALSE(data.weightedToRawRatio.has_value());
    EXPECT_FALSE(data.measuredShare.has_value());
    EXPECT_FALSE(data.nonTechnicalShare.has_value());
    // Kayıp yoksa da sorunlar listelenir; eşit (0) kayıpta sıra sorun numarasına göre.
    ASSERT_EQ(3u, data.issuesByLoss.size());
    EXPECT_EQ(1, data.issuesByLoss[0].item.issueId);
    EXPECT_EQ(3, data.issuesByLoss[2].item.issueId);
}

// --- İş birimi 3: senaryo aralıkları ------------------------------------------------

TEST(DashboardServiceTest, RowsCarryScenarioRangesConsistentWithTheScore)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    for (const DashboardRow& row : data.priorities) {
        SCOPED_TRACE(row.item.title);
        // Beklenen senaryo = öncelik puanı (sıralama beklenen senaryoya göre; karar 1)
        EXPECT_DOUBLE_EQ(row.item.score, row.netBenefitTl.expected);
        EXPECT_DOUBLE_EQ(row.item.annualizedWeightedLossTl, row.annualLossTl.expected);
        EXPECT_LE(row.netBenefitTl.pessimistic, row.netBenefitTl.optimistic);
    }
    EXPECT_EQ(Robustness::Robust, data.priorities[0].robustness);          // #1
    EXPECT_EQ(Robustness::NotProfitable, data.priorities[2].robustness);   // #3: kaybı yok
}

TEST(DashboardServiceTest, AnnualLossRangeCoversAllModules)
{
    // Kötümser: (58,5 + 40 + 40) × 365/30   iyimser: (76,5 + 50 + 50) × 365/30
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);
    EXPECT_NEAR(138.5 * 365.0 / 30.0, data.annualLossRangeTl.pessimistic, 1e-9);
    EXPECT_DOUBLE_EQ(data.annualizedWeightedLossTl, data.annualLossRangeTl.expected);
    EXPECT_NEAR(176.5 * 365.0 / 30.0, data.annualLossRangeTl.optimistic, 1e-9);
}

// --- İş birimi 4: geri ödemeye göre sıralama ------------------------------------------

TEST(DashboardServiceTest, PaybackOrderPutsFastestFirstAndNeverLast)
{
    // #2: maliyet 0, tasarruf var -> "hemen" (0 ay)
    // #1: 100 / (410,625 / 12) ≈ 2,9 ay
    // #3: kaybı yok -> "geri ödenmez"
    const Fixture f;
    const DashboardData data =
        f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions, PriorityOrder::Payback);

    ASSERT_EQ(3u, data.priorities.size());
    EXPECT_EQ(2, data.priorities[0].item.issueId);
    EXPECT_EQ(PaybackKind::Immediate, data.priorities[0].item.payback.kind);
    EXPECT_EQ(1, data.priorities[1].item.issueId);
    EXPECT_EQ(3, data.priorities[2].item.issueId);
    EXPECT_EQ(PaybackKind::Never, data.priorities[2].item.payback.kind);
}

TEST(DashboardServiceTest, SortOrderDoesNotChangeWhatIsRecommended)
{
    // Karar 4: Sıralama ölçütü değişince bir sorunun önerilip önerilmemesi değişmez.
    const Fixture f;
    const DashboardData byNet = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);
    const DashboardData byPayback =
        f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions, PriorityOrder::Payback);

    for (const DashboardRow& row : byNet.priorities) {
        const auto same = std::find_if(byPayback.priorities.begin(), byPayback.priorities.end(),
            [&](const DashboardRow& other) { return other.item.issueId == row.item.issueId; });
        ASSERT_NE(byPayback.priorities.end(), same);
        EXPECT_EQ(row.item.recommended, same->item.recommended);
        EXPECT_EQ(row.payback.expected.kind, row.item.payback.kind);   // senaryo ile plan tutarlı
    }
}

// --- İş birimi 5: yatırım sızıntısı ---------------------------------------------------

TEST(DashboardServiceTest, LeakageIsTotalAnnualLossOverInvestment)
{
    // Yatırım 10.000 TL. Beklenen: 1.916,25 / 10.000 = 0,191625
    // Kötümser: 138,5 × 365/30 / 10.000   İyimser: 176,5 × 365/30 / 10.000
    // Sınıflandırılmamış kayıp (547,5) DAHİL (karar 1).
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    EXPECT_EQ(10'000.0, data.investmentTl);
    ASSERT_TRUE(data.leakage.has_value());
    EXPECT_DOUBLE_EQ(0.191625, data.leakage->expected);
    EXPECT_NEAR(138.5 * 365.0 / 30.0 / 10'000.0, data.leakage->pessimistic, 1e-12);
    EXPECT_NEAR(176.5 * 365.0 / 30.0 / 10'000.0, data.leakage->optimistic, 1e-12);
    EXPECT_FALSE(data.leakageIsModuleContribution);
}

TEST(DashboardServiceTest, ModuleFilterShowsTheModulesContribution)
{
    // Karar 4: Modül 2'nin katkısı = 547,5 / 10.000. Modül katkıları toplamı = uygulama geneli.
    const Fixture f;
    const DashboardData module1 = f.dashboard.build(kApp, std::int64_t{1}, kStart, kEnd, kAssumptions);
    const DashboardData module2 = f.dashboard.build(kApp, std::int64_t{2}, kStart, kEnd, kAssumptions);
    const DashboardData all = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    ASSERT_TRUE(module2.leakage.has_value());
    EXPECT_DOUBLE_EQ(0.05475, module2.leakage->expected);
    EXPECT_TRUE(module2.leakageIsModuleContribution);
    EXPECT_NEAR(all.leakage->expected, module1.leakage->expected + module2.leakage->expected, 1e-12);
}

TEST(DashboardServiceTest, NoInvestmentMeansNoLeakage)
{
    // Karar 2: Yatırım girilmemişse gösterge yok.
    FakeTaskAttemptRepository attempts{scenarioAttempts};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    TimeBasedCostCalculator cost;
    AnalyticsService analytics{attempts, baseline, cost};
    NetBenefitStrategy strategy;
    ImprovementPlanner planner{strategy};
    ScenarioAnalyzer scenarios{analytics};
    FakeStructureRepository structure{{makeModule(1, "Stok")}, {makeApplication(std::nullopt)}};
    FakeIssueRepository issues{{}};
    FakeInterventionRepository interventions;
    ImpactReportService impact{analytics, attempts, issues, interventions};
    DashboardService dashboard{analytics, planner, scenarios, impact, structure, issues};

    const DashboardData data = dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);
    EXPECT_FALSE(data.investmentTl.has_value());
    EXPECT_FALSE(data.leakage.has_value());
}

// --- İş birimi 2: kök nedene göre kayıp --------------------------------------------

TEST(DashboardServiceTest, LossByRootCauseListsAllFourSortedByLoss)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    ASSERT_EQ(4u, data.lossByRootCause.size());   // kaybı 0 olanlar da listede
    EXPECT_EQ(RootCause::TeknikHata, data.lossByRootCause[0].rootCause);
    EXPECT_DOUBLE_EQ(821.25, data.lossByRootCause[0].annualizedWeightedLossTl);
    EXPECT_EQ(2u, data.lossByRootCause[0].issueCount);   // #1 ve kaybı olmayan #3 (çözülen #4 sayılmaz)
    EXPECT_EQ(RootCause::KullanimZorlugu, data.lossByRootCause[1].rootCause);
    EXPECT_DOUBLE_EQ(547.5, data.lossByRootCause[1].annualizedWeightedLossTl);
    EXPECT_EQ("Arayüzü iyileştir", data.lossByRootCause[1].action.title);

    // Kaybı 0 olan iki neden, sabit sırada (eğitim, sonra süreç) en altta.
    EXPECT_EQ(RootCause::EgitimEksigi, data.lossByRootCause[2].rootCause);
    EXPECT_EQ(RootCause::SurecUyumsuzlugu, data.lossByRootCause[3].rootCause);
    EXPECT_DOUBLE_EQ(0.0, data.lossByRootCause[3].annualizedWeightedLossTl);
}

TEST(DashboardServiceTest, SharesAreOfClassifiedLossAndAddUpToOne)
{
    const Fixture f;
    const DashboardData data = f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions);

    ASSERT_TRUE(data.nonTechnicalShare.has_value());
    EXPECT_DOUBLE_EQ(0.4, *data.nonTechnicalShare);   // 547,5 / 1.368,75

    double sum = 0.0;
    for (const RootCauseLoss& entry : data.lossByRootCause) {
        ASSERT_TRUE(entry.share.has_value());
        sum += *entry.share;
    }
    EXPECT_NEAR(1.0, sum, 1e-12);   // sınıflandırılmamış kayıp (547,5) paya katılmaz
}


TEST(DashboardServiceTest, ListsModulesOfTheApplication)
{
    const Fixture f;
    const auto modules = f.dashboard.modules(kApp);
    ASSERT_EQ(2u, modules.size());
    EXPECT_EQ("Stok", modules[0].name());
    EXPECT_TRUE(f.dashboard.modules(99).empty());
}

// --- Tampon 13b: satır uyarıları (panel ve CSV aynı metni kullanır) -----------------------------

TEST(DashboardServiceTest, RowWarningsCombineMissingCostAndUnseparatedLoss)
{
    DashboardRow row;
    row.comparative.parts = {{"is", 40, 40}};   // Tampon 21d: yeterli gözlem (az veri uyarısı bu testin konusu değil)
    EXPECT_TRUE(rowWarnings(row).empty());
    EXPECT_EQ("", rowWarningText(row));

    row.lossUnseparated = true;
    EXPECT_EQ("Kayıp ayrıştırılamadı (birlikte görülüyor)", rowWarningText(row));

    row.item.solutionCostMissing = true;
    ASSERT_EQ(2u, rowWarnings(row).size());
    EXPECT_EQ("Maliyet girilmemiş olabilir; Kayıp ayrıştırılamadı (birlikte görülüyor)", rowWarningText(row));
}

TEST(DashboardServiceTest, ManualModuleVolumeDrivesTheAnnualFigure)
{
    // Tampon 14b: Fatura modülünde dönemde 1 iş, ağırlıklı kayıp 45 TL. Yıllık işlem sayısı
    // elle 100 girilirse yıllık = 45 × 100 / 1 = 4.500 TL (veriden tahminle 45 × 365 / 30).
    Fixture f;
    const DashboardData before = f.dashboard.build(kApp, 2, kStart, kEnd, kAssumptions);
    EXPECT_DOUBLE_EQ(45.0 * 365.0 / 30.0, before.annualizedWeightedLossTl);
    ASSERT_EQ(1u, before.volumes.size());
    EXPECT_EQ(VolumeSource::PartialHistory, before.volumes[0].volume.source);

    updateModuleAnnualVolume(f.structure, 2, 100.0);
    const DashboardData after = f.dashboard.build(kApp, 2, kStart, kEnd, kAssumptions);
    EXPECT_DOUBLE_EQ(4'500.0, after.annualizedWeightedLossTl);
    EXPECT_EQ(VolumeSource::Manual, after.volumes[0].volume.source);
    EXPECT_EQ("Fatura", after.volumes[0].moduleName);
}

TEST(DashboardServiceTest, RowWarningsMentionTheComparativeAdjustment)
{
    // Tampon 15b: düzeltme tutarı uyarıda görünür (panel ve CSV aynı metin).
    DashboardRow row;
    row.comparative.parts = {{"is", 40, 40}};   // Tampon 21d: yeterli gözlem (az veri uyarısı bu testin konusu değil)
    row.comparativeAdjustmentAnnualTl = 25'632.4;
    EXPECT_EQ("Karşılaştırmalı tahminle düzeltildi (+25.632 TL/yıl)", rowWarningText(row));
}

TEST(DashboardServiceTest, DataRemembersItsSortOrder)
{
    // Tampon 16b: Panel sıralama okunu verinin kendisinden çizer.
    const Fixture f;
    EXPECT_EQ(PriorityOrder::NetBenefit, f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions).order);
    EXPECT_EQ(PriorityOrder::Payback,
              f.dashboard.build(kApp, std::nullopt, kStart, kEnd, kAssumptions, PriorityOrder::Payback).order);
}

// Tampon 21d: Kararın dayandığı veri miktarı.
TEST(DashboardServiceTest, FewObservationsAreFlaggedButTheDecisionStays)
{
    DashboardRow row;
    row.item.recommended = true;
    row.comparative.parts = {{"a", 20, 4}, {"b", 20, 3}};   // 7 gözlem
    EXPECT_EQ(7, evidenceFor(row).observations);
    EXPECT_EQ(EvidenceLevel::Insufficient, evidenceFor(row).level);
    EXPECT_EQ("Az veri (7 gözlem): karar kesin değil", rowWarningText(row));
    EXPECT_TRUE(row.item.recommended);   // karar değişmez, yalnızca uyarı

    row.comparative.parts = {{"a", 20, 10}};
    EXPECT_EQ(EvidenceLevel::Limited, evidenceFor(row).level);
    EXPECT_EQ("", rowWarningText(row));   // sınırlı: uyarı yok, panelde gösterilir
    row.comparative.parts = {{"a", 20, 29}, {"b", 5, 1}};
    EXPECT_EQ(EvidenceLevel::Sufficient, evidenceFor(row).level);   // 30
}
