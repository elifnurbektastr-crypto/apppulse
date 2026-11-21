// Kayıp süre hesabının testleri. Her test, docs/VARSAYIMLAR.md Bölüm 3'teki
// bir kuralı doğrular. Rakamlar elle hesaplanıp yorumda gösterildi.

#include "application/LossCalculator.h"

#include "domain/DomainError.h"
#include "support/AttemptFactory.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::addScenarioEvents;
using apppulse::testing::makeAttempt;
using apppulse::testing::makeOpenAttempt;

namespace {
const Assumptions kAssumptions(300.0);   // eşik 1,33, tekrar başına 5 dk, aykırı > 480
}

// --- Ölçüm (asıl yöntem) -----------------------------------------------------------

TEST(LossCalculatorTest, SlowAttemptLosesTheFullDifference)
{
    // Bölüm 3 senaryosu: beklenen 12 dk, gerçek 30 dk.
    // 30 > 12 × 1,33 = 15,96 -> yavaş. Kayıp = 30 - 12 = 18 dk (eşiği aşan kısım değil, TAMAMI).
    TaskAttempt attempt = makeAttempt(30.0, TaskOutcome::BaskaYoldaTamamlandi);
    addScenarioEvents(attempt);

    const AttemptLoss loss = calculateAttemptLoss(attempt, 12.0, kAssumptions);
    EXPECT_DOUBLE_EQ(18.0, loss.lostMinutes);
    EXPECT_EQ(LossBasis::Measured, loss.basis);
}

TEST(LossCalculatorTest, EventsDoNotAddToMeasuredLoss)
{
    // Karar 8 (çifte sayım yok): Olayların tahmini 35 dk ama ölçüm varken
    // kayıp yine 18 dk. Olaylar kaybın NEDENİNİ açıklar, üstüne eklenmez.
    TaskAttempt withEvents = makeAttempt(30.0);
    addScenarioEvents(withEvents);
    const TaskAttempt withoutEvents = makeAttempt(30.0);

    EXPECT_DOUBLE_EQ(calculateAttemptLoss(withoutEvents, 12.0, kAssumptions).lostMinutes,
                     calculateAttemptLoss(withEvents, 12.0, kAssumptions).lostMinutes);
}

TEST(LossCalculatorTest, AttemptBelowThresholdHasNoLoss)
{
    // Beklenen 12, gerçek 15: 15 < 15,96 -> yavaş değil. Olayları olsa bile kayıp 0.
    TaskAttempt attempt = makeAttempt(15.0);
    addScenarioEvents(attempt);

    const AttemptLoss loss = calculateAttemptLoss(attempt, 12.0, kAssumptions);
    EXPECT_DOUBLE_EQ(0.0, loss.lostMinutes);
    EXPECT_EQ(LossBasis::NotSlow, loss.basis);
}

TEST(LossCalculatorTest, ExactlyAtThresholdIsNotSlow)
{
    // Kural "büyüktür" (>): Eşiğe tam eşit süre yavaş sayılmaz.
    // Kesirli sayı yuvarlama hatası olmasın diye eşik 1,5 ve beklenen 10: sınır tam 15.
    Assumptions assumptions(300.0);
    assumptions.setSlownessThreshold(1.5);

    EXPECT_EQ(LossBasis::NotSlow, calculateAttemptLoss(makeAttempt(15.0), 10.0, assumptions).basis);
    EXPECT_EQ(LossBasis::Measured, calculateAttemptLoss(makeAttempt(15.5), 10.0, assumptions).basis);
}

TEST(LossCalculatorTest, ThresholdFollowsTheAssumption)
{
    // Eşik 3'e çıkarılırsa 30 dk'lık deneme (12 × 3 = 36'nın altında) artık yavaş değil.
    Assumptions tolerant(300.0);
    tolerant.setSlownessThreshold(3.0);
    EXPECT_EQ(LossBasis::NotSlow, calculateAttemptLoss(makeAttempt(30.0), 12.0, tolerant).basis);
}

// --- Yedek tahmin --------------------------------------------------------------------

TEST(LossCalculatorTest, WithoutBaselineEventsAreUsedAsEstimate)
{
    // Baseline yok -> tahmin: 3 tekrar × 5 dk + 20 dk Excel = 35 dk
    TaskAttempt attempt = makeAttempt(30.0);
    addScenarioEvents(attempt);

    const AttemptLoss loss = calculateAttemptLoss(attempt, std::nullopt, kAssumptions);
    EXPECT_DOUBLE_EQ(35.0, loss.lostMinutes);
    EXPECT_EQ(LossBasis::Estimated, loss.basis);
}

TEST(LossCalculatorTest, UnknownDurationFallsBackToEstimateEvenWithBaseline)
{
    // Onaylanan karar 4: Bitiş zamanı yoksa süre ölçülemez -> yedek tahmin.
    TaskAttempt attempt = makeOpenAttempt();
    addScenarioEvents(attempt);

    const AttemptLoss loss = calculateAttemptLoss(attempt, 12.0, kAssumptions);
    EXPECT_DOUBLE_EQ(35.0, loss.lostMinutes);
    EXPECT_EQ(LossBasis::Estimated, loss.basis);
}

TEST(LossCalculatorTest, EstimateWithoutEventsIsZero)
{
    const AttemptLoss loss = calculateAttemptLoss(makeAttempt(30.0), std::nullopt, kAssumptions);
    EXPECT_DOUBLE_EQ(0.0, loss.lostMinutes);
    EXPECT_EQ(LossBasis::Estimated, loss.basis);
}

// --- Aykırı değer ve geçersiz girdi -----------------------------------------------

TEST(LossCalculatorTest, OutlierIsExcludedCompletely)
{
    // 600 dk > 480: açık unutulmuş ekran. Ne ölçüm ne de olay tahmini sayılır.
    TaskAttempt attempt = makeAttempt(600.0);
    addScenarioEvents(attempt);

    for (std::optional<double> expected : {std::optional<double>{12.0}, std::optional<double>{}}) {
        const AttemptLoss loss = calculateAttemptLoss(attempt, expected, kAssumptions);
        EXPECT_DOUBLE_EQ(0.0, loss.lostMinutes);
        EXPECT_EQ(LossBasis::Outlier, loss.basis);
    }
}

TEST(LossCalculatorTest, NonPositiveBaselineIsRejected)
{
    EXPECT_THROW(calculateAttemptLoss(makeAttempt(30.0), 0.0, kAssumptions), DomainError);
}
