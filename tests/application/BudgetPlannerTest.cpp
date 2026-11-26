// Tampon 20b: Bütçe kısıtlı düzeltme seçimi. Rakamlar demodaki dört sorunun öncelik listesinden
// (elle doğrulanabilir): maliyet / beklenen net fayda.
//   1 Fatura ekranı karmaşık      5.000 TL  +28.339
//   2 Sayım ekranı bilinmiyor     3.000 TL  +21.045
//   3 Stok kaydında zaman aşımı  40.000 TL  +13.036
//   4 Onay akışı süreçle uyumsuz 15.000 TL   -9.735

#include "application/BudgetPlanner.h"

#include <gtest/gtest.h>

#include <vector>

using namespace apppulse::application;

namespace {

DashboardRow row(std::int64_t id, double cost, double net)
{
    DashboardRow r;
    r.item.issueId = id;
    r.item.solutionCostTl = cost;
    r.item.expectedAnnualSavingsTl = net + cost;   // net = tasarruf − maliyet
    r.netBenefitTl = {net - 1'000.0, net, net + 1'000.0};
    return r;
}

std::vector<DashboardRow> demoRows()
{
    return {row(1, 5'000.0, 28'339.0), row(2, 3'000.0, 21'045.0), row(3, 40'000.0, 13'036.0),
            row(4, 15'000.0, -9'735.0)};
}

} // namespace

TEST(BudgetPlannerTest, SmallBudgetTakesTheTwoCheapWins)
{
    const BudgetPlan plan = planWithinBudget(demoRows(), 10'000.0);
    EXPECT_EQ((std::vector<std::int64_t>{1, 2}), plan.best.issueIds);
    EXPECT_DOUBLE_EQ(8'000.0, plan.best.costTl);
    EXPECT_DOUBLE_EQ(49'384.0, plan.best.netBenefitTl.expected);
    EXPECT_DOUBLE_EQ(57'384.0, plan.best.annualSavingsTl);
    EXPECT_TRUE(plan.best.withinBudget);
    EXPECT_FALSE(plan.approximate);
}

TEST(BudgetPlannerTest, ExpensiveSingleFixDoesNotCrowdOutBetterCombination)
{
    // 40.000 TL: tek başına sığan pahalı düzeltme (+13.036) yerine iki ucuz düzeltme (+49.384).
    const BudgetPlan plan = planWithinBudget(demoRows(), 40'000.0);
    EXPECT_EQ((std::vector<std::int64_t>{1, 2}), plan.best.issueIds);
    EXPECT_DOUBLE_EQ(49'384.0, plan.best.netBenefitTl.expected);
}

TEST(BudgetPlannerTest, EnoughBudgetTakesAllProfitableButNeverALosingFix)
{
    const BudgetPlan plan = planWithinBudget(demoRows(), 100'000.0);
    EXPECT_EQ((std::vector<std::int64_t>{1, 2, 3}), plan.best.issueIds);   // 4 (eksi net fayda) hiç seçilmez
    EXPECT_DOUBLE_EQ(48'000.0, plan.best.costTl);
    EXPECT_DOUBLE_EQ(62'420.0, plan.best.netBenefitTl.expected);   // Genel bakıştaki "+62.420 TL"
    EXPECT_EQ(3, plan.candidateCount);
}

TEST(BudgetPlannerTest, NoBudgetMeansOnlyFreeFixes)
{
    EXPECT_TRUE(planWithinBudget(demoRows(), 0.0).best.issueIds.empty());
    std::vector<DashboardRow> rows = demoRows();
    rows.push_back(row(5, 0.0, 500.0));   // maliyetsiz düzeltme: bütçe 0 olsa da yapılır
    EXPECT_EQ((std::vector<std::int64_t>{5}), planWithinBudget(rows, 0.0).best.issueIds);
}

TEST(BudgetPlannerTest, EqualBenefitPrefersTheCheaperSet)
{
    const std::vector<DashboardRow> rows = {row(1, 6'000.0, 10'000.0), row(2, 2'000.0, 4'000.0),
                                            row(3, 2'000.0, 6'000.0)};
    // {1} = 10.000 (6.000 TL) ve {2,3} = 10.000 (4.000 TL): aynı fayda, ucuz olan.
    const BudgetPlan plan = planWithinBudget(rows, 6'000.0);
    EXPECT_EQ((std::vector<std::int64_t>{2, 3}), plan.best.issueIds);
    EXPECT_DOUBLE_EQ(4'000.0, plan.best.costTl);
}

TEST(BudgetPlannerTest, ManualSelectionIsSummedAndFlaggedWhenOverBudget)
{
    const BudgetSelection mine = evaluateSelection(demoRows(), {3, 1}, 10'000.0);
    EXPECT_EQ((std::vector<std::int64_t>{1, 3}), mine.issueIds);   // satır sırasıyla
    EXPECT_DOUBLE_EQ(45'000.0, mine.costTl);
    EXPECT_DOUBLE_EQ(41'375.0, mine.netBenefitTl.expected);
    EXPECT_DOUBLE_EQ(39'375.0, mine.netBenefitTl.pessimistic);
    EXPECT_FALSE(mine.withinBudget);
}

TEST(BudgetPlannerTest, ManyCandidatesUseTheApproximateMethodAndStayWithinBudget)
{
    std::vector<DashboardRow> rows;
    for (int i = 1; i <= 25; ++i) {
        rows.push_back(row(i, 1'000.0 * i + 300.0, 2'000.0 + 150.0 * (i % 7)));
    }
    const BudgetPlan plan = planWithinBudget(rows, 30'000.0);
    EXPECT_TRUE(plan.approximate);
    EXPECT_EQ(25, plan.candidateCount);
    EXPECT_TRUE(plan.best.withinBudget);
    EXPECT_LE(plan.best.costTl, 30'000.0);
    // En ucuz kalemleri sırayla almaktan (açgözlü) kötü değil: 1..6 numaralı kalemler 22.800 TL'ye sığar.
    double greedy = 0.0;
    for (int i = 1; i <= 6; ++i) {
        greedy += rows[static_cast<std::size_t>(i - 1)].netBenefitTl.expected;
    }
    EXPECT_GE(plan.best.netBenefitTl.expected, greedy);
}
