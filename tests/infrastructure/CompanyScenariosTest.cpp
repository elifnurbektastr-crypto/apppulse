// Tampon 20d: Karar doğrulaması — 5 şirket senaryosu (data/import/senaryolar, tools/senaryo_uret.py).
// Beklentiler veri üretilmeden ÖNCE yazıldı (betiğin başında); burada otomatik denetlenir.
// "RAPOR|" ile başlayan satırlar docs/TEST_RAPORU.md'deki rakamların kaynağıdır.

#include "application/AnalyticsService.h"
#include "application/BudgetPlanner.h"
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
#include <iostream>
#include <string>
#include <vector>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

std::filesystem::path scenarioFolder(const std::string& name)
{
    return std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "import" / "senaryolar" / name;
}

DashboardData buildFor(SqliteDatabase& db, const ImportSummary& s)
{
    const SqliteTaskAttemptRepository attempts(db);
    const SqliteIssueRepository issues(db);
    const SqliteStructureRepository structure(db);
    const SqliteTaskBaselineRepository baselines(db);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ScenarioAnalyzer scenarios(analytics);
    const SqliteInterventionRepository interventions(db);
    const ImpactReportService impact(analytics, attempts, issues, interventions);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db).findByOrganization(s.organizationId);
    return dashboard.build(s.applicationId, std::nullopt, s.period.start, s.period.end, assumptions);
}

struct Loaded {
    ImportData data;
    ImportSummary summary;
    DashboardData dashboard;
};

// Her senaryo kendi veritabanında (demo yalnızca varsayımları kopyalamak için: 300 TL/saat vb.).
Loaded load(SqliteDatabase& db, const std::string& name)
{
    const DemoSummary demo = seedDemoScenario(db);
    Loaded l;
    l.data = readImportFolder(scenarioFolder(name));
    if (!l.data.ok()) {
        throw std::runtime_error(name + ": " + l.data.errors.front().toString());
    }
    l.summary = importIntoDatabase(db, l.data, name, demo.organizationId);
    l.dashboard = buildFor(db, l.summary);
    return l;
}

double classifiedShare(const DashboardData& d, RootCause cause)
{
    for (const RootCauseLoss& c : d.lossByRootCause) {
        if (c.rootCause == cause) {
            return c.share.value_or(0.0);
        }
    }
    return 0.0;
}

// Ortak denetimler: dönem, tutarlılık, gerçekçilik.
void checkCommon(const Loaded& l)
{
    const DashboardData& d = l.dashboard;
    EXPECT_EQ(DateTime(2026, 11, 1), l.summary.period.start);
    EXPECT_EQ(DateTime(2026, 12, 1), l.summary.period.end);
    // Tutarlılık: parçalar toplamı verir.
    double causes = 0.0;
    for (const RootCauseLoss& c : d.lossByRootCause) {
        causes += c.annualizedWeightedLossTl;
    }
    EXPECT_NEAR(d.annualizedWeightedLossTl, causes + d.unclassifiedAnnualizedLossTl + d.resolvedAnnualizedLossTl, 1e-6);
    double places = 0.0;
    for (const PlaceLoss& p : d.lossByPlace) {
        places += p.annualizedWeightedLossTl;
    }
    EXPECT_NEAR(d.annualizedWeightedLossTl, places, 1e-6);
    // Gerçekçilik: kaybedilen süre, dönemde işlere harcanan toplam süreyi aşamaz.
    double workedMinutes = 0.0;
    for (const ImportedAttempt& a : l.data.attempts) {
        if (a.startedAt >= l.summary.period.start && a.startedAt < l.summary.period.end && a.endedAt) {
            workedMinutes += a.startedAt.minutesUntil(*a.endedAt);
        }
    }
    EXPECT_LT(d.periodLostHours * 60.0, workedMinutes);
    EXPECT_GT(d.annualizedWeightedLossTl, 0.0);
    std::cout << "RAPOR|" << l.summary.organizationName << "|deneme=" << l.summary.attemptCount
              << "|yillik=" << static_cast<long long>(d.annualizedWeightedLossTl + 0.5)
              << "|donem_saat=" << d.periodLostHours << "|calisilan_saat=" << workedMinutes / 60.0
              << "|teknik_disi=" << d.nonTechnicalShare.value_or(0.0) << '\n';
    for (const DashboardRow& r : d.priorities) {
        std::cout << "RAPOR|  " << r.item.title << "|" << static_cast<int>(r.item.rootCause)
                  << "|oneri=" << r.item.recommended << "|kayip=" << static_cast<long long>(r.item.annualizedWeightedLossTl)
                  << "|maliyet=" << static_cast<long long>(r.item.solutionCostTl)
                  << "|net=" << static_cast<long long>(r.netBenefitTl.expected) << "|saglamlik="
                  << robustnessLabel(r.robustness) << '\n';
    }
}

} // namespace

TEST(CompanyScenariosTest, S1_TechnicalErrorsAreFoundAndFixedFirst)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const Loaded l = load(db, "1_teknik_hata");
    checkCommon(l);
    const DashboardData& d = l.dashboard;
    EXPECT_GT(classifiedShare(d, RootCause::TeknikHata), 0.80);
    ASSERT_FALSE(d.priorities.empty());
    EXPECT_EQ(RootCause::TeknikHata, d.priorities.front().item.rootCause);
    EXPECT_EQ(ActionType::FixDefect, d.priorities.front().item.action.type);
    int technicalRecommended = 0;
    for (const DashboardRow& r : d.priorities) {
        technicalRecommended += r.item.rootCause == RootCause::TeknikHata && r.item.recommended ? 1 : 0;
    }
    EXPECT_EQ(3, technicalRecommended);
}

TEST(CompanyScenariosTest, S2_UsabilityProblemIsNotMistakenForABug)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const Loaded l = load(db, "2_kullanim_zorlugu");
    checkCommon(l);
    const DashboardData& d = l.dashboard;
    ASSERT_TRUE(d.nonTechnicalShare.has_value());
    EXPECT_GT(*d.nonTechnicalShare, 0.80);
    ASSERT_FALSE(d.priorities.empty());
    EXPECT_EQ(RootCause::KullanimZorlugu, d.priorities.front().item.rootCause);
    EXPECT_EQ(ActionType::ImproveInterface, d.priorities.front().item.action.type);
    EXPECT_NE("PDF oluşturma hatası", d.priorities.front().item.title);
}

TEST(CompanyScenariosTest, S3_TrainingGapComesFirstWithTrainingAction)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const Loaded l = load(db, "3_egitim_eksigi");
    checkCommon(l);
    const DashboardData& d = l.dashboard;
    ASSERT_FALSE(d.priorities.empty());
    const DashboardRow& top = d.priorities.front();
    EXPECT_EQ("Yeni personel hatalı kayıt", top.item.title);
    EXPECT_EQ(ActionType::ProvideTraining, top.item.action.type);
    EXPECT_EQ(Robustness::Robust, top.robustness);
}

TEST(CompanyScenariosTest, S4_BigLossButExpensiveFixesAreNotRecommended)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const Loaded l = load(db, "4_yuksek_maliyet");
    checkCommon(l);
    const DashboardData& d = l.dashboard;
    for (const DashboardRow& r : d.priorities) {
        EXPECT_FALSE(r.item.recommended) << r.item.title;
        EXPECT_LT(r.netBenefitTl.expected, 0.0) << r.item.title;
    }
    EXPECT_TRUE(planWithinBudget(d.priorities, 1'000'000.0).best.issueIds.empty());
}

TEST(CompanyScenariosTest, S5_LimitedBudgetBeatsPickingTheBiggestFirst)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const Loaded l = load(db, "5_sinirli_butce");
    checkCommon(l);
    const DashboardData& d = l.dashboard;
    constexpr double kBudget = 20'000.0;
    const BudgetPlan plan = planWithinBudget(d.priorities, kBudget);
    EXPECT_TRUE(plan.best.withinBudget);
    EXPECT_FALSE(plan.approximate);

    // Açgözlü karşılaştırma: net faydası en yüksekten başla, sığanı al.
    std::vector<DashboardRow> byNet = d.priorities;
    std::sort(byNet.begin(), byNet.end(), [](const DashboardRow& a, const DashboardRow& b) {
        return a.netBenefitTl.expected > b.netBenefitTl.expected;
    });
    std::vector<std::int64_t> greedy;
    double spent = 0.0;
    for (const DashboardRow& r : byNet) {
        if (r.netBenefitTl.expected > 0.0 && spent + r.item.solutionCostTl <= kBudget) {
            greedy.push_back(r.item.issueId);
            spent += r.item.solutionCostTl;
        }
    }
    const BudgetSelection greedySelection = evaluateSelection(d.priorities, greedy, kBudget);
    std::cout << "RAPOR|butce|plan_net=" << static_cast<long long>(plan.best.netBenefitTl.expected)
              << "|plan_maliyet=" << static_cast<long long>(plan.best.costTl) << "|plan_adet=" << plan.best.issueIds.size()
              << "|acgozlu_net=" << static_cast<long long>(greedySelection.netBenefitTl.expected)
              << "|acgozlu_maliyet=" << static_cast<long long>(greedySelection.costTl)
              << "|acgozlu_adet=" << greedySelection.issueIds.size() << '\n';
    EXPECT_GT(plan.best.netBenefitTl.expected, greedySelection.netBenefitTl.expected);
    EXPECT_GE(plan.best.issueIds.size(), 2u);

    // Bağımsız denetim (planlayıcının kodunu kullanmadan): bütün alt kümeler arasında bütçeye sığan en
    // yüksek net fayda, planınkiyle aynı olmalı.
    const std::size_t n = d.priorities.size();
    double bruteBest = 0.0;
    for (std::uint32_t mask = 0; mask < (1u << n); ++mask) {
        double cost = 0.0;
        double net = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            if (mask & (1u << i)) {
                cost += d.priorities[i].item.solutionCostTl;
                net += d.priorities[i].netBenefitTl.expected;
            }
        }
        if (cost <= kBudget) {
            bruteBest = std::max(bruteBest, net);
        }
    }
    EXPECT_NEAR(bruteBest, plan.best.netBenefitTl.expected, 1e-6);
}

TEST(CompanyScenariosTest, SameDataTwiceGivesTheSameDecisions)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const ImportData data = readImportFolder(scenarioFolder("5_sinirli_butce"));
    ASSERT_TRUE(data.ok());
    const ImportSummary first = importIntoDatabase(db, data, "tekrar", demo.organizationId);
    const ImportSummary second = importIntoDatabase(db, data, "tekrar", demo.organizationId);
    EXPECT_NE(first.organizationId, second.organizationId);   // ayrı kurumlar
    const DashboardData a = buildFor(db, first);
    const DashboardData b = buildFor(db, second);
    EXPECT_DOUBLE_EQ(a.annualizedWeightedLossTl, b.annualizedWeightedLossTl);
    ASSERT_EQ(a.priorities.size(), b.priorities.size());
    for (std::size_t i = 0; i < a.priorities.size(); ++i) {
        EXPECT_EQ(a.priorities[i].item.title, b.priorities[i].item.title);
        EXPECT_DOUBLE_EQ(a.priorities[i].netBenefitTl.expected, b.priorities[i].netBenefitTl.expected);
    }
}
