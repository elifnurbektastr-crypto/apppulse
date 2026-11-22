// Önce/sonra karşılaştırması testleri (veritabanısız, sahte depolarla).
//
// Elle hesaplanmış senaryo (300 TL/saat, beklenen süre 12 dk, iyileştirme T = 15 Kasım,
// veri sonu 1 Aralık, pencere 30 gün):
//   a) 1 Ekim 09:00   12 dk, olaysız     -> kayıp yok (yalnızca "veri başlangıcı")
//   b) 1 Kasım 09:00  30 dk, sürtünme #1 -> ölçüm 18 dk, tamamı #1 (OTOMATIK): 18/60×300×0,9 = 81 TL
//   c) 20 Kasım 09:00 20 dk, sürtünme #1 -> ölçüm  8 dk:                       8/60×300×0,9 = 36 TL
//   Tampon 14: Yıllık hacim iki pencere için AYNI (geçmiş veri sonuna kadar):
//     1 Ekim – 1 Aralık 61 gün, 3 deneme -> yılda 3 × 365 / 61 = 17,95 deneme.
//     Her pencerede 1 deneme -> çarpan 17,95 (iş başına kayıp × yıllık iş sayısı).
//   önce  = [16 Ekim, 15 Kasım): 81 × 1095/61 = 1.454,02 TL/yıl
//   sonra = [15 Kasım, 1 Aralık): 36 × 1095/61 =   646,23 TL/yıl
//   gerçekleşen = 45 × 1095/61   tahmini = 81 × 1095/61 × 0,5   gerçekleşme = 45 / 40,5 = 1,11
//   (Eski kural gün başınaydı: 16 günlük "sonra" yoğun göründüğü için oran 1/3 çıkıyordu.
//    İş başına kayıp 81 -> 36 TL, yani %56 azalmış; tahmin %50 idi.)

#include "application/ImpactReportService.h"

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

const DateTime kApplied = DateTime(2026, 11, 15);
const DateTime kDataEnd = DateTime(2026, 12, 1);
const Assumptions kAssumptions(300.0);

TaskAttempt attemptAt(const DateTime& start, double minutes, bool friction)
{
    TaskAttempt attempt(1, "stok_guncelleme", "u", start, start.plusMinutes(minutes), TaskOutcome::SistemdeTamamlandi);
    if (friction) {
        auto event = std::make_unique<FrictionEvent>(start.plusMinutes(5), DataSource::Otomatik, FrictionKind::Hata, 2, 3);
        event->setIssueId(1);
        attempt.addEvent(std::move(event));
    }
    return attempt;
}

std::vector<TaskAttempt> scenario()
{
    std::vector<TaskAttempt> attempts;
    attempts.push_back(attemptAt(DateTime(2026, 10, 1, 9, 0, 0), 12.0, false));
    attempts.push_back(attemptAt(DateTime(2026, 11, 1, 9, 0, 0), 30.0, true));
    attempts.push_back(attemptAt(DateTime(2026, 11, 20, 9, 0, 0), 20.0, true));
    return attempts;
}

Issue issueOne()
{
    Issue issue(1, "Zaman aşımı", "performans");   // oran varsayılan 0,5
    issue.setId(1);
    return issue;
}

Intervention fixAt(const DateTime& when)
{
    Intervention fix(1, when, std::string("Düzeltme"));
    fix.setId(7);
    return fix;
}

// Test eşikleri: Senaryoda pencere başına tek deneme var, bu yüzden en az 1 deneme.
struct Fixture {
    explicit Fixture(std::vector<Intervention> list)
        : interventions(std::move(list), {{1, 1}})
    {
    }
    FakeTaskAttemptRepository attempts{scenario};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    TimeBasedCostCalculator cost;
    AnalyticsService analytics{attempts, baseline, cost};
    FakeIssueRepository issues{{issueOne()}};
    FakeInterventionRepository interventions;
    ImpactReportService service{analytics, attempts, issues, interventions, 30.0, 14.0, 1};
};

} // namespace

TEST(ImpactReportServiceTest, BeforeAfterNumbersMatchTheHandCalculation)
{
    const Fixture f({fixAt(kApplied)});
    const auto impacts = f.service.analyze({1}, kDataEnd, kAssumptions);

    ASSERT_EQ(1u, impacts.size());
    const InterventionImpact& impact = impacts[0];
    EXPECT_EQ(7, impact.interventionId);
    EXPECT_EQ("Zaman aşımı", impact.issueTitle);
    EXPECT_EQ("Düzeltme", impact.note);
    EXPECT_DOUBLE_EQ(30.0, impact.beforeDays);
    EXPECT_DOUBLE_EQ(16.0, impact.afterDays);
    EXPECT_EQ(1, impact.beforeAttempts);
    EXPECT_EQ(1, impact.afterAttempts);
    constexpr double kFactor = 3.0 * 365.0 / 61.0;
    EXPECT_NEAR(81.0 * kFactor, impact.beforeAnnualLossTl, 1e-9);
    EXPECT_NEAR(36.0 * kFactor, impact.afterAnnualLossTl, 1e-9);
    EXPECT_NEAR(45.0 * kFactor, impact.realizedAnnualSavingsTl, 1e-9);
    EXPECT_NEAR(40.5 * kFactor, impact.estimatedAnnualSavingsTl, 1e-9);
    ASSERT_TRUE(impact.realizationRate.has_value());
    EXPECT_NEAR(45.0 / 40.5, *impact.realizationRate, 1e-12);
}

TEST(ImpactReportServiceTest, TooLittleAfterDataHidesTheRate)
{
    // Karar 2: Veri 20 Kasım'da bitiyorsa "sonra" penceresi 5 gün < 14 -> yetersiz veri.
    // Rakamlar yine raporlanır ama gerçekleşme oranı gösterilmez.
    const Fixture f({fixAt(kApplied)});
    const auto impacts = f.service.analyze({1}, DateTime(2026, 11, 20), kAssumptions);

    ASSERT_EQ(1u, impacts.size());
    EXPECT_FALSE(impacts[0].sufficientData);
    EXPECT_FALSE(impacts[0].realizationRate.has_value());
    EXPECT_DOUBLE_EQ(5.0, impacts[0].afterDays);
    // Geçmiş 20 Kasım'a kadar: 1 Ekim – 20 Kasım 50 gün, 2 deneme -> çarpan 2 × 365 / 50 = 14,6.
    EXPECT_NEAR(81.0 * 14.6, impacts[0].beforeAnnualLossTl, 1e-9);
}

TEST(ImpactReportServiceTest, BeforeWindowIsCutAtTheStartOfData)
{
    // Veri 1 Ekim 09:00'da başlıyor; 10 Ekim'deki iyileştirmenin "önce" penceresi ~9 gün.
    const Fixture f({fixAt(DateTime(2026, 10, 10))});
    const auto impacts = f.service.analyze({1}, kDataEnd, kAssumptions);

    ASSERT_EQ(1u, impacts.size());
    EXPECT_NEAR(8.625, impacts[0].beforeDays, 1e-9);   // 1 Ekim 09:00 -> 10 Ekim 00:00
    EXPECT_FALSE(impacts[0].sufficientData);
    EXPECT_FALSE(impacts[0].realizationRate.has_value());
}

TEST(ImpactReportServiceTest, InterventionAfterTheDataIsSkipped)
{
    const Fixture f({fixAt(DateTime(2026, 12, 5))});
    EXPECT_TRUE(f.service.analyze({1}, kDataEnd, kAssumptions).empty());
}

TEST(ImpactReportServiceTest, OnlySelectedModulesAreAnalyzed)
{
    const Fixture f({fixAt(kApplied)});
    EXPECT_TRUE(f.service.analyze({2}, kDataEnd, kAssumptions).empty());   // sorun #1 modül 1'de
}

TEST(ImpactReportServiceTest, NoBeforeLossMeansNoRate)
{
    // Tahmini tasarruf 0 ise oran tanımsız (0'a bölme yok). İyileştirme 25 Ekim'de: "önce"
    // penceresinde (1 Ekim 09:00 - 25 Ekim, ~23,6 gün) yalnızca kayıpsız deneme var.
    const Fixture f({fixAt(DateTime(2026, 10, 25))});
    const auto impacts = f.service.analyze({1}, kDataEnd, kAssumptions);
    ASSERT_EQ(1u, impacts.size());
    EXPECT_DOUBLE_EQ(0.0, impacts[0].estimatedAnnualSavingsTl);
    EXPECT_FALSE(impacts[0].realizationRate.has_value());
}

TEST(ImpactReportServiceTest, FullWeeksStartOnMondayInsideTheData)
{
    // Veri 1 Ekim (Perşembe) 09:00 - 1 Aralık: ilk tam hafta 5 Ekim, son tam hafta 23 Kasım.
    // 30 Kasım haftası 7 Aralık'a uzandığı için tam değil.
    const auto weeks = fullWeekStarts(DateTime(2026, 10, 1, 9, 0, 0), kDataEnd);
    ASSERT_EQ(8u, weeks.size());
    EXPECT_EQ(DateTime(2026, 10, 5), weeks.front());
    EXPECT_EQ(DateTime(2026, 11, 23), weeks.back());
}

TEST(ImpactReportServiceTest, MondayMidnightStartCountsAsAFullWeek)
{
    EXPECT_EQ(DateTime(2026, 10, 5), fullWeekStarts(DateTime(2026, 10, 5), kDataEnd).front());
    // Pazartesi 09:00'da başlayan veri: o hafta eksik, ilk tam hafta 12 Ekim.
    EXPECT_EQ(DateTime(2026, 10, 12), fullWeekStarts(DateTime(2026, 10, 5, 9, 0, 0), kDataEnd).front());
    // Bir haftadan kısa veri: hiç tam hafta yok.
    EXPECT_TRUE(fullWeekStarts(DateTime(2026, 11, 23), DateTime(2026, 11, 29)).empty());
}

TEST(ImpactReportServiceTest, WeeklySeriesIsNotAnnualized)
{
    // b) 1 Kasım (Pazar) -> 26 Ekim haftası: 81 TL; c) 20 Kasım -> 16 Kasım haftası: 36 TL.
    const Fixture f({fixAt(kApplied)});
    const auto impacts = f.service.analyze({1}, kDataEnd, kAssumptions);
    ASSERT_EQ(1u, impacts.size());
    const auto& weekly = impacts[0].weekly;
    ASSERT_EQ(8u, weekly.size());

    double total = 0.0;
    for (const WeeklyLoss& week : weekly) {
        total += week.weightedLossTl;
        if (week.weekStart == DateTime(2026, 10, 26)) {
            EXPECT_DOUBLE_EQ(81.0, week.weightedLossTl);
            EXPECT_EQ(1, week.attempts);
        } else if (week.weekStart == DateTime(2026, 11, 16)) {
            EXPECT_DOUBLE_EQ(36.0, week.weightedLossTl);
        } else {
            EXPECT_DOUBLE_EQ(0.0, week.weightedLossTl);
        }
    }
    EXPECT_DOUBLE_EQ(117.0, total);
}

TEST(ImpactReportServiceTest, InvalidThresholdsAreRejected)
{
    FakeTaskAttemptRepository attempts{scenario};
    FixedBaselineCalculator baseline{{}};
    TimeBasedCostCalculator cost;
    AnalyticsService analytics{attempts, baseline, cost};
    FakeIssueRepository issues{{}};
    FakeInterventionRepository interventions;
    EXPECT_THROW(ImpactReportService(analytics, attempts, issues, interventions, 0.0), DomainError);
}
