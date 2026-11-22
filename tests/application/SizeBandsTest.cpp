// Tampon 12a (S1 düzeltmesi): iş büyüklüğüne göre gruplanmış beklenen süre.
//
// Elle hesaplanmış senaryo (iş türü "fatura_kesme"):
//   temiz denemeler: 5 × 2 kalem (10 dk), 5 × 5 kalem (15 dk), 5 × 9 kalem (20 dk)
//   üçte birlik sınırlar: 15 değerin 5. ve 10. değeri -> 2 ve 5
//   grup medyanları: küçük (≤ 2) 10 dk, orta (≤ 5) 15 dk, büyük (> 5) 20 dk

#include "application/SizeBands.h"

#include "application/AnalyticsService.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

#include <memory>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::testing;

namespace {

const Assumptions kAssumptions(300.0);

TaskAttempt sized(int index, std::optional<int> units, double minutes, bool friction = false)
{
    const DateTime start = DateTime(2026, 11, 2, 9, 0, 0).plusMinutes(index * 600.0);
    TaskAttempt attempt(1, "fatura_kesme", "u1", start, start.plusMinutes(minutes), TaskOutcome::SistemdeTamamlandi);
    attempt.setWorkUnits(units);
    if (friction) {
        auto event = std::make_unique<FrictionEvent>(start.plusMinutes(1.0), DataSource::Otomatik, FrictionKind::Hata, 2, 2);
        event->setIssueId(1);
        attempt.addEvent(std::move(event));
    }
    return attempt;
}

std::vector<TaskAttempt> cleanSample()
{
    std::vector<TaskAttempt> attempts;
    int i = 0;
    for (int k = 0; k < 5; ++k) {
        attempts.push_back(sized(i++, 2, 10.0));
        attempts.push_back(sized(i++, 5, 15.0));
        attempts.push_back(sized(i++, 9, 20.0));
    }
    return attempts;
}

} // namespace

TEST(SizeBandsTest, WorkUnitsMustBePositive)
{
    TaskAttempt attempt = sized(0, std::nullopt, 10.0);
    EXPECT_FALSE(attempt.workUnits().has_value());
    EXPECT_THROW(attempt.setWorkUnits(0), DomainError);
    attempt.setWorkUnits(3);
    EXPECT_EQ(3, attempt.workUnits());
}

TEST(SizeBandsTest, TertileEdgesAndBandMediansMatchTheHandCalculation)
{
    const SizeBands bands = buildSizeBands(cleanSample(), 1, "fatura_kesme", kAssumptions);
    ASSERT_TRUE(bands.active());
    EXPECT_EQ(2, bands.lowerEdge);
    EXPECT_EQ(5, bands.upperEdge);
    EXPECT_DOUBLE_EQ(10.0, *bands.medians[0]);
    EXPECT_DOUBLE_EQ(15.0, *bands.medians[1]);
    EXPECT_DOUBLE_EQ(20.0, *bands.medians[2]);
    EXPECT_EQ(5, bands.sampleCounts[2]);
    EXPECT_EQ(0, bands.bandOf(1));
    EXPECT_EQ(1, bands.bandOf(4));
    EXPECT_EQ(2, bands.bandOf(30));
}

TEST(SizeBandsTest, AttemptUsesItsOwnBandOrFallsBackToTheTaskLevel)
{
    const SizeBands bands = buildSizeBands(cleanSample(), 1, "fatura_kesme", kAssumptions);
    EXPECT_DOUBLE_EQ(20.0, *expectedMinutesFor(sized(99, 9, 30.0), 12.0, bands));            // büyük grup
    EXPECT_DOUBLE_EQ(12.0, *expectedMinutesFor(sized(99, std::nullopt, 30.0), 12.0, bands));  // büyüklük yok
    EXPECT_FALSE(expectedMinutesFor(sized(99, std::nullopt, 30.0), std::nullopt, bands).has_value());
}

TEST(SizeBandsTest, TooFewSizedCleanAttemptsMeanNoBands)
{
    // 3 grup × 5 = 15 temiz örnekten azsa gruplama yok: eski davranış.
    std::vector<TaskAttempt> few;
    for (int i = 0; i < 14; ++i) {
        few.push_back(sized(i, 3, 10.0));
    }
    const SizeBands bands = buildSizeBands(few, 1, "fatura_kesme", kAssumptions);
    EXPECT_FALSE(bands.active());
    EXPECT_DOUBLE_EQ(12.0, *expectedMinutesFor(sized(99, 3, 30.0), 12.0, bands));
}

TEST(SizeBandsTest, BandWithFewSamplesFallsBackForThatBandOnly)
{
    // Büyük grupta yalnızca 4 örnek: o grubun denemeleri genel beklenen süreyi kullanır.
    std::vector<TaskAttempt> attempts;
    int i = 0;
    for (int k = 0; k < 6; ++k) {
        attempts.push_back(sized(i++, 2, 10.0));
        attempts.push_back(sized(i++, 5, 15.0));
    }
    for (int k = 0; k < 4; ++k) {
        attempts.push_back(sized(i++, 9, 20.0));
    }
    const SizeBands bands = buildSizeBands(attempts, 1, "fatura_kesme", kAssumptions);
    ASSERT_TRUE(bands.active());
    EXPECT_FALSE(bands.medians[2].has_value());
    EXPECT_DOUBLE_EQ(12.0, *expectedMinutesFor(sized(99, 9, 30.0), 12.0, bands));
}

TEST(SizeBandsTest, AnalyticsComparesABigTaskWithBigTasks)
{
    // 9 kalemlik, hatalı, 30 dk'lık deneme: Büyük işlerin medyanı 20 dk -> kayıp 10 dk.
    // (Büyüklük kullanılmasaydı iş türünün genel 12 dk'sıyla kayıp 18 dk olurdu.)
    FakeTaskAttemptRepository attempts{[] {
        std::vector<TaskAttempt> all = cleanSample();
        all.push_back(sized(50, 9, 30.0, true));
        return all;
    }};
    FixedBaselineCalculator baseline{{{"fatura_kesme", 12.0}}};
    TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const ModuleLossReport report =
        analytics.analyzeModule(1, DateTime(2026, 11, 1), DateTime(2026, 12, 1), kAssumptions);
    ASSERT_EQ(1u, report.issues.size());
    EXPECT_DOUBLE_EQ(10.0, report.issues[0].totals.measuredMinutes);
}
