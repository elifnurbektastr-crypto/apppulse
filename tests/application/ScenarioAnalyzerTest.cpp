// İş birimi 3: duyarlılık analizi testleri (veritabanısız, sahte depolarla).
//
// Elle hesaplanmış senaryo (300 TL/saat, 30 gün, yıllık çarpan 365/30, delta 0,1):
//   a) 30 dk, beklenen 12 -> ölçüm 18 dk: sürtünme #1 (OTOMATIK) 9 dk + kaçış #1 (CALISAN) 9 dk
//      her pay ağırlıksız 45 TL
//   b) 22 dk olaysız -> ölçüm 10 dk, sınıfsız (OTOMATIK), ağırlıksız 50 TL
//
//   Sorun #1 yıllık ağırlıklı kayıp:
//     kötümser  (0,8 / 0,5):  45×0,8 + 45×0,5 = 58,5  -> × 365/30 = 711,75
//     beklenen  (0,9 / 0,6):  45×0,9 + 45×0,6 = 67,5  -> 821,25
//     iyimser   (1,0 / 0,7):  45×1,0 + 45×0,7 = 76,5  -> 930,75
//   Oranlar 0,3 / 0,5 / 0,7. Maliyete göre net fayda ve etiket:
//     maliyet  100:  113,525 /  310,625 / 551,525  -> Sağlam
//     maliyet  300:  -86,475 /  110,625 / 351,525  -> Varsayıma bağlı
//     maliyet  500: -286,475 /  -89,375 / 151,525  -> Yalnızca iyimser senaryoda kârlı
//     maliyet 1000: -786,475 / -589,375 / -348,475 -> Kârlı değil

#include "application/ScenarioAnalyzer.h"

#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "support/AttemptFactory.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::testing;

namespace {

const DateTime kStart = DateTime(2026, 11, 1);
const DateTime kEnd = DateTime(2026, 12, 1);
const Assumptions kAssumptions(300.0);

std::vector<TaskAttempt> scenarioAttempts()
{
    std::vector<TaskAttempt> attempts;
    TaskAttempt a = makeAttempt(30.0, TaskOutcome::BaskaYoldaTamamlandi);
    addScenarioEvents(a);
    a.events()[0]->setIssueId(1);
    a.events()[1]->setIssueId(1);
    attempts.push_back(std::move(a));
    attempts.push_back(makeAttempt(22.0));
    return attempts;
}

Issue issueWithCost(double cost, std::int64_t id = 1)
{
    Issue issue(1, "Zaman aşımı", "performans");   // oranlar varsayılan: 0,3 / 0,5 / 0,7
    issue.setSolutionCost(cost);
    issue.setId(id);
    return issue;
}

struct Fixture {
    FakeTaskAttemptRepository attempts{scenarioAttempts};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    TimeBasedCostCalculator cost;
    AnalyticsService analytics{attempts, baseline, cost};
    ScenarioAnalyzer analyzer{analytics};

    ModuleScenarios analyze(const std::vector<Issue>& issues, const Assumptions& assumptions = kAssumptions) const
    {
        const ModuleLossReport expected = analytics.analyzeModule(1, kStart, kEnd, assumptions);
        return analyzer.analyzeModule(expected, issues, assumptions);
    }
};

} // namespace

// --- Saf yardımcılar ------------------------------------------------------------------

TEST(ScenarioAnalyzerTest, AssumptionsForShiftsWeightsByDeltaAndClamps)
{
    const Assumptions pessimistic = assumptionsFor(Scenario::Pessimistic, kAssumptions);
    const Assumptions optimistic = assumptionsFor(Scenario::Optimistic, kAssumptions);

    EXPECT_DOUBLE_EQ(0.8, pessimistic.confidenceWeight(DataSource::Otomatik));
    EXPECT_DOUBLE_EQ(0.5, pessimistic.confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_DOUBLE_EQ(0.9, pessimistic.confidenceWeight(DataSource::Dogrulanmis));
    EXPECT_DOUBLE_EQ(1.0, optimistic.confidenceWeight(DataSource::Otomatik));
    EXPECT_DOUBLE_EQ(0.7, optimistic.confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_DOUBLE_EQ(1.0, optimistic.confidenceWeight(DataSource::Dogrulanmis));   // 1,1 değil: sıkıştırıldı

    // Senaryo YALNIZCA katsayıları değiştirir (onaylanan karar 4).
    EXPECT_DOUBLE_EQ(kAssumptions.hourlyCost(), pessimistic.hourlyCost());
    EXPECT_DOUBLE_EQ(kAssumptions.slownessThreshold(), optimistic.slownessThreshold());
}

TEST(ScenarioAnalyzerTest, LargeDeltaClampsAtZero)
{
    Assumptions wide(300.0);
    wide.setConfidenceDelta(0.5);
    const Assumptions pessimistic = assumptionsFor(Scenario::Pessimistic, wide);
    EXPECT_DOUBLE_EQ(0.0, pessimistic.confidenceWeight(DataSource::YoneticiTahmini));   // 0,5 − 0,5
    EXPECT_NEAR(0.1, pessimistic.confidenceWeight(DataSource::CalisanBildirimi), 1e-12);
}

TEST(ScenarioAnalyzerTest, ExpectedScenarioIsTheBaseAssumptions)
{
    const Assumptions expected = assumptionsFor(Scenario::Expected, kAssumptions);
    for (DataSource source : kAllDataSources) {
        EXPECT_DOUBLE_EQ(kAssumptions.confidenceWeight(source), expected.confidenceWeight(source));
    }
}

TEST(ScenarioAnalyzerTest, RatioForScenario)
{
    Issue issue = issueWithCost(0.0);
    issue.setRemediableRatios(0.2, 0.6, 0.9);
    EXPECT_DOUBLE_EQ(0.2, remediableRatioFor(Scenario::Pessimistic, issue));
    EXPECT_DOUBLE_EQ(0.6, remediableRatioFor(Scenario::Expected, issue));
    EXPECT_DOUBLE_EQ(0.9, remediableRatioFor(Scenario::Optimistic, issue));
}

TEST(ScenarioAnalyzerTest, RobustnessBoundaries)
{
    // Sınırda 0: "kârlı" değildir (kural "> 0").
    EXPECT_EQ(Robustness::Robust, classifyRobustness({1.0, 2.0, 3.0}));
    EXPECT_EQ(Robustness::AssumptionDependent, classifyRobustness({0.0, 2.0, 3.0}));
    EXPECT_EQ(Robustness::OptimisticOnly, classifyRobustness({-1.0, 0.0, 3.0}));
    EXPECT_EQ(Robustness::NotProfitable, classifyRobustness({-3.0, -2.0, 0.0}));
    EXPECT_EQ("Varsayıma bağlı", robustnessLabel(Robustness::AssumptionDependent));
}

// --- Elle hesaplanmış senaryo -------------------------------------------------------

TEST(ScenarioAnalyzerTest, AnnualLossPerScenario)
{
    const Fixture f;
    const ModuleScenarios result = f.analyze({issueWithCost(100.0)});
    ASSERT_EQ(1u, result.issues.size());
    EXPECT_DOUBLE_EQ(711.75, result.issues[0].annualLossTl.pessimistic);
    EXPECT_DOUBLE_EQ(821.25, result.issues[0].annualLossTl.expected);
    EXPECT_DOUBLE_EQ(930.75, result.issues[0].annualLossTl.optimistic);
}

TEST(ScenarioAnalyzerTest, NetBenefitAndRobustnessDependOnSolutionCost)
{
    const Fixture f;
    struct Case { double cost; double pessimistic, expected, optimistic; Robustness label; };
    const Case cases[] = {
        {100.0, 113.525, 310.625, 551.525, Robustness::Robust},
        {300.0, -86.475, 110.625, 351.525, Robustness::AssumptionDependent},
        {500.0, -286.475, -89.375, 151.525, Robustness::OptimisticOnly},
        {1000.0, -786.475, -589.375, -348.475, Robustness::NotProfitable},
    };
    for (const Case& c : cases) {
        // SCOPED_TRACE: Başarısız olursa hangi maliyet satırında olduğunu mesaja ekler.
        SCOPED_TRACE("maliyet " + std::to_string(c.cost));
        const IssueScenarios s = f.analyze({issueWithCost(c.cost)}).issues[0];
        EXPECT_NEAR(c.pessimistic, s.netBenefitTl.pessimistic, 1e-9);
        EXPECT_NEAR(c.expected, s.netBenefitTl.expected, 1e-9);
        EXPECT_NEAR(c.optimistic, s.netBenefitTl.optimistic, 1e-9);
        EXPECT_EQ(c.label, s.robustness);
    }
}

TEST(ScenarioAnalyzerTest, ExpectedScenarioMatchesTheNetBenefitStrategy)
{
    // Tutarlılık: Beklenen senaryo, önceliklendirmenin kullandığı puanla aynı olmalı.
    const Fixture f;
    const Issue issue = issueWithCost(300.0);
    const IssueScenarios s = f.analyze({issue}).issues[0];
    EXPECT_DOUBLE_EQ(NetBenefitStrategy().score(issue, s.annualLossTl.expected), s.netBenefitTl.expected);
}

TEST(ScenarioAnalyzerTest, ScenariosAreOrderedPessimisticToOptimistic)
{
    // Katsayılar ve oranlar birlikte kötüleştiği için kötümser ≤ beklenen ≤ iyimser.
    const Fixture f;
    const ModuleScenarios result = f.analyze({issueWithCost(300.0)});
    const IssueScenarios& s = result.issues[0];
    EXPECT_LE(s.annualLossTl.pessimistic, s.annualLossTl.expected);
    EXPECT_LE(s.annualLossTl.expected, s.annualLossTl.optimistic);
    EXPECT_LE(s.netBenefitTl.pessimistic, s.netBenefitTl.expected);
    EXPECT_LE(s.netBenefitTl.expected, s.netBenefitTl.optimistic);
}

TEST(ScenarioAnalyzerTest, ModuleTotalIncludesUnclassifiedLoss)
{
    // Toplam: #1 + sınıfsız (10 dk OTOMATIK, ağırlıksız 50 TL)
    //   kötümser (58,5 + 40) × 365/30 = 1.198,4167   beklenen 112,5 × 365/30 = 1.368,75
    //   iyimser  (76,5 + 50) × 365/30 = 1.539,0833
    const Fixture f;
    const ModuleScenarios result = f.analyze({issueWithCost(100.0)});
    EXPECT_NEAR(98.5 * 365.0 / 30.0, result.totalAnnualLossTl.pessimistic, 1e-9);
    EXPECT_DOUBLE_EQ(1368.75, result.totalAnnualLossTl.expected);
    EXPECT_NEAR(126.5 * 365.0 / 30.0, result.totalAnnualLossTl.optimistic, 1e-9);
}

TEST(ScenarioAnalyzerTest, IssueWithoutLossCostsItsSolutionInEveryScenario)
{
    const Fixture f;
    const ModuleScenarios result = f.analyze({issueWithCost(100.0), issueWithCost(50.0, 2)});
    const IssueScenarios& silent = result.issues[1];
    EXPECT_DOUBLE_EQ(0.0, silent.annualLossTl.optimistic);
    EXPECT_DOUBLE_EQ(-50.0, silent.netBenefitTl.optimistic);
    EXPECT_EQ(Robustness::NotProfitable, silent.robustness);
}

TEST(ScenarioAnalyzerTest, PaybackPerScenarioIsLongerWhenPessimistic)
{
    // İş birimi 4. Maliyet 300; tasarruflar: kötümser 711,75×0,3 = 213,525
    //   beklenen 821,25×0,5 = 410,625   iyimser 930,75×0,7 = 651,525
    const Fixture f;
    const IssueScenarios s = f.analyze({issueWithCost(300.0)}).issues[0];
    EXPECT_NEAR(300.0 / (213.525 / 12.0), s.payback.pessimistic.months, 1e-9);   // ≈ 16,9 ay
    EXPECT_NEAR(300.0 / (410.625 / 12.0), s.payback.expected.months, 1e-9);      // ≈ 8,8 ay
    EXPECT_NEAR(300.0 / (651.525 / 12.0), s.payback.optimistic.months, 1e-9);    // ≈ 5,5 ay
    EXPECT_GT(s.payback.pessimistic.months, s.payback.optimistic.months);
}

TEST(ScenarioAnalyzerTest, UnsavedIssueIsRejected)
{
    const Fixture f;
    const Issue unsaved(1, "Kaydedilmemiş", "genel");
    EXPECT_THROW(f.analyze({unsaved}), DomainError);
}
