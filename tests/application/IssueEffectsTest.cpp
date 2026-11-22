// Tampon 13a (S2 düzeltmesi): Sorunların tek başına etkisi ve etkiye göre kayıp paylaştırma.

#include "application/IssueEffects.h"
#include "application/LossAllocation.h"
#include "application/ModuleLossReport.h"
#include "support/AttemptFactory.h"

#include <gtest/gtest.h>

#include <map>
#include <memory>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::kTestStart;
using apppulse::testing::makeAttempt;

namespace {

const Assumptions kAssumptions(300.0);

void addFriction(TaskAttempt& attempt, std::optional<std::int64_t> issueId,
                 DataSource source = DataSource::Otomatik)
{
    auto event = std::make_unique<FrictionEvent>(kTestStart.plusMinutes(1), source, FrictionKind::Hata);
    if (issueId.has_value()) {
        event->setIssueId(*issueId);
    }
    attempt.addEvent(std::move(event));
}

// Denemeleri bir arada tutar (MeasuredAttempt işaretçi taşır; denemeler yaşamalı).
struct AttemptSet {
    std::vector<std::unique_ptr<TaskAttempt>> owned;
    std::vector<MeasuredAttempt> measured;

    TaskAttempt& add(AttemptLoss loss, std::initializer_list<std::int64_t> issues)
    {
        owned.push_back(std::make_unique<TaskAttempt>(makeAttempt(30.0)));
        for (std::int64_t id : issues) {
            addFriction(*owned.back(), id);
        }
        measured.push_back({owned.back().get(), loss});
        return *owned.back();
    }
};

// Tek başına etkisi bilinen sorunlar: A (#1) 10 dk, B (#2) 0 dk (5'er deneme).
IssueEffects effectsAtenBzero()
{
    IssueEffects effects;
    for (int i = 0; i < kMinimumSoloAttempts; ++i) {
        effects.addSoloAttempt(1, 10.0);
        effects.addSoloAttempt(2, 0.0);
    }
    return effects;
}

std::map<IssueKey, double> minutesByIssue(const std::vector<LossShare>& shares)
{
    std::map<IssueKey, double> sums;
    for (const LossShare& share : shares) {
        sums[share.issueId] += share.minutes;
    }
    return sums;
}

} // namespace

// --- estimateIssueEffects ----------------------------------------------------------------

TEST(IssueEffectsTest, SoloEffectIsTheMeanAndNotSlowAttemptsCountAsZero)
{
    // Karar 2: 3 yavaş (12 dk) + 2 yavaş değil -> ortalama 36 / 5 = 7,2 dk.
    AttemptSet set;
    for (int i = 0; i < 3; ++i) set.add({12.0, LossBasis::Measured}, {1});
    for (int i = 0; i < 2; ++i) set.add({0.0, LossBasis::NotSlow}, {1});

    const IssueEffects effects = estimateIssueEffects(set.measured);
    ASSERT_TRUE(effects.knownEffect(1).has_value());
    EXPECT_DOUBLE_EQ(7.2, *effects.knownEffect(1));
}

TEST(IssueEffectsTest, EffectIsUnknownBelowTheMinimumGroup)
{
    // Karar 3: 4 tek başına deneme yetmez.
    AttemptSet set;
    for (int i = 0; i < kMinimumSoloAttempts - 1; ++i) set.add({12.0, LossBasis::Measured}, {1});
    EXPECT_FALSE(estimateIssueEffects(set.measured).knownEffect(1).has_value());
}

TEST(IssueEffectsTest, OnlySoloMeasuredAttemptsCount)
{
    AttemptSet set;
    set.add({12.0, LossBasis::Measured}, {1, 2});       // birlikte: sayılmaz
    set.add({12.0, LossBasis::Measured}, {1, 1});       // aynı sorunun 2 olayı: tek başına sayılır
    set.add({0.0, LossBasis::Outlier}, {1});            // aykırı: sayılmaz
    set.add({35.0, LossBasis::Estimated}, {1});         // yedek tahmin: sayılmaz
    set.add({12.0, LossBasis::Measured}, {});           // olaysız: kimseye sayılmaz

    const IssueEffects effects = estimateIssueEffects(set.measured);
    EXPECT_EQ(1, effects.all().at(1).soloAttempts);
    EXPECT_EQ(0u, effects.all().count(2));
    EXPECT_EQ(1u, effects.all().size());
}

TEST(IssueEffectsTest, SuspectedEscapeDoesNotMakeAnAttemptCoOccurring)
{
    // Şüpheli kaçış bölmeye katılmadığı için "birlikte görülme" de sayılmaz.
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    auto escape = std::make_unique<WorkaroundEvent>(kTestStart.plusMinutes(2), DataSource::SupheliKacis,
                                                    "Excel", 15.0);
    escape->setIssueId(2);
    attempt.addEvent(std::move(escape));

    const auto keys = splittingIssueKeys(attempt);
    ASSERT_EQ(1u, keys.size());
    EXPECT_EQ(IssueKey{1}, keys.front());
}

// --- allocateLoss: etkiye göre paylaştırma -------------------------------------------------

TEST(IssueEffectsAllocationTest, IneffectiveIssueGetsNothingWhenEffectsAreKnown)
{
    // S2'nin özü: A 10 dk, B 0 dk etkili; birlikte 12 dk kayıp -> hepsi A'ya.
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 2);

    const auto shares = allocateLoss(attempt, {12.0, LossBasis::Measured}, kAssumptions, effectsAtenBzero());
    ASSERT_EQ(1u, shares.size());
    EXPECT_EQ(1, shares[0].issueId);
    EXPECT_DOUBLE_EQ(12.0, shares[0].minutes);
    EXPECT_FALSE(shares[0].unseparated);
}

TEST(IssueEffectsAllocationTest, LossIsSplitInProportionToKnownEffects)
{
    IssueEffects effects;
    for (int i = 0; i < kMinimumSoloAttempts; ++i) {
        effects.addSoloAttempt(1, 9.0);
        effects.addSoloAttempt(2, 3.0);
    }
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 2);

    const auto sums = minutesByIssue(allocateLoss(attempt, {20.0, LossBasis::Measured}, kAssumptions, effects));
    EXPECT_DOUBLE_EQ(15.0, sums.at(1));   // 20 × 9 / 12
    EXPECT_DOUBLE_EQ(5.0, sums.at(2));    // 20 × 3 / 12
}

TEST(IssueEffectsAllocationTest, AllZeroEffectsLeaveTheLossUnclassified)
{
    IssueEffects effects;
    for (int i = 0; i < kMinimumSoloAttempts; ++i) {
        effects.addSoloAttempt(1, 0.0);
        effects.addSoloAttempt(2, 0.0);
    }
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 2);

    const auto shares = allocateLoss(attempt, {12.0, LossBasis::Measured}, kAssumptions, effects);
    ASSERT_EQ(1u, shares.size());
    EXPECT_FALSE(shares[0].issueId.has_value());
    EXPECT_EQ(DataSource::Otomatik, shares[0].source);
    EXPECT_DOUBLE_EQ(12.0, shares[0].minutes);
}

TEST(IssueEffectsAllocationTest, UnknownEffectFallsBackToEqualSplitAndIsMarked)
{
    // Karar 4: B'nin etkisi bilinmiyor (veri yok) -> eşit bölme, paylar işaretli.
    IssueEffects effects;
    for (int i = 0; i < kMinimumSoloAttempts; ++i) {
        effects.addSoloAttempt(1, 10.0);
    }
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 2);

    const auto shares = allocateLoss(attempt, {12.0, LossBasis::Measured}, kAssumptions, effects);
    ASSERT_EQ(2u, shares.size());
    for (const LossShare& share : shares) {
        EXPECT_DOUBLE_EQ(6.0, share.minutes);
        EXPECT_TRUE(share.unseparated);
    }
}

TEST(IssueEffectsAllocationTest, SplitUnitIsTheIssueNotTheEvent)
{
    // Karar 5: A'nın 3 olayı, B'nin 1 olayı; etkiler bilinmiyor -> A 6, B 6 (eskiden 9 / 3).
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 1);
    addFriction(attempt, 1);
    addFriction(attempt, 2);

    const auto shares = allocateLoss(attempt, {12.0, LossBasis::Measured}, kAssumptions);
    EXPECT_EQ(4u, shares.size());   // olay başına bir pay (kaynak/güven olaydan gelir)
    const auto sums = minutesByIssue(shares);
    EXPECT_DOUBLE_EQ(6.0, sums.at(1));
    EXPECT_DOUBLE_EQ(6.0, sums.at(2));
}

TEST(IssueEffectsAllocationTest, SingleIssueIsNeverMarkedUnseparated)
{
    TaskAttempt attempt = makeAttempt(30.0);
    addFriction(attempt, 1);
    addFriction(attempt, 1, DataSource::CalisanBildirimi);

    for (const LossShare& share : allocateLoss(attempt, {12.0, LossBasis::Measured}, kAssumptions)) {
        EXPECT_EQ(1, share.issueId);
        EXPECT_DOUBLE_EQ(6.0, share.minutes);
        EXPECT_FALSE(share.unseparated);
    }
}

// --- LossTotals::mostlyUnseparated ----------------------------------------------------------

TEST(IssueEffectsAllocationTest, MostlyUnseparatedNeedsMoreThanHalf)
{
    LossTotals totals;
    totals.measuredMinutes = 10.0;
    totals.unseparatedMinutes = 5.0;
    EXPECT_FALSE(totals.mostlyUnseparated());   // tam yarı: hayır
    totals.unseparatedMinutes = 5.1;
    EXPECT_TRUE(totals.mostlyUnseparated());
    EXPECT_FALSE(LossTotals{}.mostlyUnseparated());   // kayıp yoksa uyarı da yok
}
