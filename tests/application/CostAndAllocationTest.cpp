// Maliyet (TimeBasedCostCalculator) ve dağıtma (allocateLoss) testleri.
// Rakamlar, 5b planındaki örnekle aynı: 18 dk ölçülen kayıp, 300 TL/saat.

#include "application/LossAllocation.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "support/AttemptFactory.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::addScenarioEvents;
using apppulse::testing::makeAttempt;

namespace {
const Assumptions kAssumptions(300.0);
}

// --- TimeBasedCostCalculator --------------------------------------------------------

TEST(TimeBasedCostCalculatorTest, ConvertsMinutesToTl)
{
    const TimeBasedCostCalculator cost;
    EXPECT_DOUBLE_EQ(45.0, cost.costTl(9.0, kAssumptions));    // 9/60 × 300
    EXPECT_DOUBLE_EQ(300.0, cost.costTl(60.0, kAssumptions));  // 1 saat
}

TEST(TimeBasedCostCalculatorTest, WeightedCostUsesSourceConfidence)
{
    const TimeBasedCostCalculator cost;
    EXPECT_DOUBLE_EQ(27.0, cost.weightedCostTl(9.0, DataSource::CalisanBildirimi, kAssumptions));   // 45 × 0,6
    EXPECT_DOUBLE_EQ(40.5, cost.weightedCostTl(9.0, DataSource::Otomatik, kAssumptions));           // 45 × 0,9
    EXPECT_DOUBLE_EQ(45.0, cost.weightedCostTl(9.0, DataSource::Dogrulanmis, kAssumptions));        // 45 × 1,0
}

TEST(TimeBasedCostCalculatorTest, RejectsNegativeMinutes)
{
    const TimeBasedCostCalculator cost;
    EXPECT_THROW(cost.costTl(-1.0, kAssumptions), DomainError);
}

// --- allocateLoss: ölçülen kayıp ----------------------------------------------------

TEST(LossAllocationTest, MeasuredLossIsSplitEquallyAcrossAllEvents)
{
    // 18 dk, 2 olay -> 9 + 9. Hata olayı sorun #1'e, Excel olayı sorunsuz.
    TaskAttempt attempt = makeAttempt(30.0);
    addScenarioEvents(attempt);
    attempt.events()[0]->setIssueId(1);

    const auto shares = allocateLoss(attempt, {18.0, LossBasis::Measured}, kAssumptions);

    ASSERT_EQ(2u, shares.size());
    EXPECT_EQ(1, shares[0].issueId);
    EXPECT_DOUBLE_EQ(9.0, shares[0].minutes);
    EXPECT_EQ(DataSource::Otomatik, shares[0].source);

    EXPECT_FALSE(shares[1].issueId.has_value());          // -> sınıflandırılmamış
    EXPECT_DOUBLE_EQ(9.0, shares[1].minutes);
    EXPECT_EQ(DataSource::CalisanBildirimi, shares[1].source);
}

TEST(LossAllocationTest, MeasuredSharesAddUpToTheWholeLoss)
{
    // Dağıtma kayıp yaratmamalı ya da kaybettirmemeli: payların toplamı = kayıp.
    TaskAttempt attempt = makeAttempt(30.0);
    addScenarioEvents(attempt);
    attempt.addEvent(std::make_unique<FrictionEvent>(
        apppulse::testing::kTestStart, DataSource::Otomatik, FrictionKind::Yavaslik));   // 3. olay

    double sum = 0.0;
    for (const auto& share : allocateLoss(attempt, {20.0, LossBasis::Measured}, kAssumptions)) {
        sum += share.minutes;
    }
    EXPECT_NEAR(20.0, sum, 1e-9);   // 20/3 kesirli; yuvarlama payı ile karşılaştır
}

TEST(LossAllocationTest, MeasuredLossWithoutEventsIsUnclassifiedAndAutomatic)
{
    const auto shares = allocateLoss(makeAttempt(30.0), {18.0, LossBasis::Measured}, kAssumptions);
    ASSERT_EQ(1u, shares.size());
    EXPECT_FALSE(shares[0].issueId.has_value());
    EXPECT_DOUBLE_EQ(18.0, shares[0].minutes);
    EXPECT_EQ(DataSource::Otomatik, shares[0].source);
}

// --- allocateLoss: tahmini kayıp ve sıfır kayıp ---------------------------------------

TEST(LossAllocationTest, EstimatedLossKeepsEachEventsOwnEstimate)
{
    // Eşit bölme (17,5 + 17,5) DEĞİL: hata 15 dk, Excel 20 dk.
    TaskAttempt attempt = makeAttempt(30.0);
    addScenarioEvents(attempt);

    const auto shares = allocateLoss(attempt, {35.0, LossBasis::Estimated}, kAssumptions);
    ASSERT_EQ(2u, shares.size());
    EXPECT_DOUBLE_EQ(15.0, shares[0].minutes);
    EXPECT_DOUBLE_EQ(20.0, shares[1].minutes);
}

TEST(LossAllocationTest, NoLossProducesNoShares)
{
    TaskAttempt attempt = makeAttempt(30.0);
    addScenarioEvents(attempt);
    EXPECT_TRUE(allocateLoss(attempt, {0.0, LossBasis::NotSlow}, kAssumptions).empty());
    EXPECT_TRUE(allocateLoss(attempt, {0.0, LossBasis::Outlier}, kAssumptions).empty());
}
