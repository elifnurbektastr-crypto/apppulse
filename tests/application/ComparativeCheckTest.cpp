// Tampon 9a: karşılaştırmalı kontrol (Bölüm 7.3).
//
// Elle hesaplanmış senaryo (sorun #1, "stok_guncelleme"):
//   hatasız: 10, 11, 12, 12, 13, 14 dk   -> medyan 12
//   hatalı (tamamlanmış): 20, 22, 24, 26, 28 dk -> medyan 24
//   dışarıda: terk edilen 3 dk'lık hatalı deneme, 600 dk'lık aykırı hatalı deneme
//   karşılaştırmalı tahmin = (24 − 12) × 5 = 60 dk

#include "application/ComparativeCheck.h"
#include "application/DisplayNames.h"

#include "application/AnalyticsService.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/FrictionEvent.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

#include <memory>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::testing;

namespace {

const Assumptions kAssumptions(300.0);

TaskAttempt attempt(int index, const std::string& taskType, double minutes, bool friction,
                    TaskOutcome outcome = TaskOutcome::SistemdeTamamlandi, std::int64_t issueId = 1)
{
    const DateTime start = DateTime(2026, 11, 2, 9, 0, 0).plusMinutes(index * 600.0);
    TaskAttempt result(1, taskType, "u1", start, start.plusMinutes(minutes), outcome);
    if (friction) {
        auto event = std::make_unique<FrictionEvent>(start.plusMinutes(1.0), DataSource::Otomatik, FrictionKind::Hata, 2, 2);
        event->setIssueId(issueId);
        result.addEvent(std::move(event));
    }
    return result;
}

std::vector<TaskAttempt> scenario(int errorCount = 5)
{
    std::vector<TaskAttempt> attempts;
    int i = 0;
    for (double m : {10.0, 11.0, 12.0, 12.0, 13.0, 14.0}) {
        attempts.push_back(attempt(i++, "stok_guncelleme", m, false));
    }
    const double errors[] = {20.0, 22.0, 24.0, 26.0, 28.0};
    for (int k = 0; k < errorCount; ++k) {
        attempts.push_back(attempt(i++, "stok_guncelleme", errors[k], true));
    }
    attempts.push_back(attempt(i++, "stok_guncelleme", 3.0, true, TaskOutcome::Terk));   // terk: dışarıda
    attempts.push_back(attempt(i++, "stok_guncelleme", 600.0, true));                    // aykırı: dışarıda
    attempts.push_back(attempt(i++, "stok_guncelleme", 40.0, true, TaskOutcome::SistemdeTamamlandi, 2));   // başka sorun
    return attempts;
}

std::vector<const TaskAttempt*> pointers(const std::vector<TaskAttempt>& attempts)
{
    std::vector<const TaskAttempt*> result;
    for (const TaskAttempt& a : attempts) {
        result.push_back(&a);
    }
    return result;
}

} // namespace

TEST(ComparativeCheckTest, MediansAndComparativeEstimateMatchTheHandCalculation)
{
    const auto attempts = scenario();
    const ComparativeCheck check = compareIssueLoss(pointers(attempts), 1, 70.0, kAssumptions);

    ASSERT_EQ(1u, check.parts.size());
    const ComparisonPart& part = check.parts[0];
    EXPECT_EQ("stok_guncelleme", part.taskType);
    EXPECT_EQ(6, part.cleanCount);
    EXPECT_EQ(5, part.errorCount);   // terk, aykırı ve başka sorunun denemesi sayılmadı
    EXPECT_DOUBLE_EQ(12.0, *part.cleanMedian);
    EXPECT_DOUBLE_EQ(24.0, *part.errorMedian);
    EXPECT_TRUE(part.sufficient);
    EXPECT_DOUBLE_EQ(60.0, check.comparativeMinutes);
    EXPECT_DOUBLE_EQ(70.0, check.assignedMinutes);
    ASSERT_TRUE(check.ratio.has_value());
    EXPECT_NEAR(70.0 / 60.0, *check.ratio, 1e-12);
    EXPECT_EQ(Consistency::Consistent, check.consistency);
}

TEST(ComparativeCheckTest, LabelsFollowTheOneAndAHalfFactor)
{
    const auto attempts = scenario();
    EXPECT_EQ(Consistency::Consistent, compareIssueLoss(pointers(attempts), 1, 90.0, kAssumptions).consistency);    // 1,5
    EXPECT_EQ(Consistency::AssignmentHigh, compareIssueLoss(pointers(attempts), 1, 100.0, kAssumptions).consistency); // 1,67
    EXPECT_EQ(Consistency::AssignmentLow, compareIssueLoss(pointers(attempts), 1, 30.0, kAssumptions).consistency);  // 0,5
    EXPECT_EQ(Consistency::Consistent, compareIssueLoss(pointers(attempts), 1, 40.0, kAssumptions).consistency);     // 0,667
}

TEST(ComparativeCheckTest, FewerThanFiveErrorAttemptsIsInsufficient)
{
    const auto attempts = scenario(4);
    const ComparativeCheck check = compareIssueLoss(pointers(attempts), 1, 70.0, kAssumptions);
    EXPECT_EQ(Consistency::InsufficientData, check.consistency);
    EXPECT_FALSE(check.ratio.has_value());
    ASSERT_EQ(1u, check.parts.size());
    EXPECT_FALSE(check.parts[0].sufficient);   // yine de listelenir (panelde ipucu)
    EXPECT_DOUBLE_EQ(0.0, check.comparativeMinutes);
}

TEST(ComparativeCheckTest, TaskTypesAreComparedSeparatelyAndSummed)
{
    auto attempts = scenario();
    int i = 100;
    for (int k = 0; k < 5; ++k) {
        attempts.push_back(attempt(i++, "sayim_girisi", 20.0, false));
        attempts.push_back(attempt(i++, "sayim_girisi", 30.0, true));
    }
    // stok: 60 dk + sayım: (30 − 20) × 5 = 50 dk. Her iş türü kendi hatasızlarıyla karşılaştırılır.
    const ComparativeCheck check = compareIssueLoss(pointers(attempts), 1, 110.0, kAssumptions);
    ASSERT_EQ(2u, check.parts.size());
    EXPECT_EQ("sayim_girisi", check.parts[0].taskType);   // ada göre sıralı
    EXPECT_DOUBLE_EQ(110.0, check.comparativeMinutes);
    EXPECT_NEAR(1.0, *check.ratio, 1e-12);
}

TEST(ComparativeCheckTest, ErrorsThatAreNotSlowerMeanTheAssignmentIsHigh)
{
    std::vector<TaskAttempt> attempts;
    int i = 0;
    for (int k = 0; k < 5; ++k) {
        attempts.push_back(attempt(i++, "stok_guncelleme", 12.0, false));
        attempts.push_back(attempt(i++, "stok_guncelleme", 11.0, true));   // hatalılar daha hızlı
    }
    const ComparativeCheck check = compareIssueLoss(pointers(attempts), 1, 25.0, kAssumptions);
    EXPECT_FALSE(check.ratio.has_value());   // karşılaştırmalı <= 0: oran tanımsız
    EXPECT_EQ(Consistency::AssignmentHigh, check.consistency);
}

TEST(ComparativeCheckTest, SizedAttemptsAreComparedWithinTheirBand)
{
    // Tampon 12b: Temiz denemeler 5 × 2 kalem (10 dk), 5 × 5 kalem (15 dk), 5 × 9 kalem (20 dk).
    // 5 hatalı deneme 9 kalemlik ve 26 dk. Grup içinde: (26 − 20) × 5 = 30 dk.
    // Gruplanmasaydı tüm temizlerin medyanı 15 dk ile (26 − 15) × 5 = 55 dk çıkardı (zorluk da hataya yazılırdı).
    std::vector<TaskAttempt> attempts;
    int i = 0;
    for (int k = 0; k < 5; ++k) {
        for (const auto& [units, minutes] : {std::pair{2, 10.0}, std::pair{5, 15.0}, std::pair{9, 20.0}}) {
            TaskAttempt clean = attempt(i++, "fatura_kesme", minutes, false);
            clean.setWorkUnits(units);
            attempts.push_back(std::move(clean));
        }
        TaskAttempt error = attempt(i++, "fatura_kesme", 26.0, true);
        error.setWorkUnits(9);
        attempts.push_back(std::move(error));
    }
    const std::map<std::string, SizeBands> bands = {
        {"fatura_kesme", buildSizeBands(attempts, 1, "fatura_kesme", kAssumptions)}};

    const ComparativeCheck grouped = compareIssueLoss(pointers(attempts), 1, 30.0, kAssumptions, bands);
    ASSERT_EQ(1u, grouped.parts.size());
    EXPECT_TRUE(grouped.parts[0].stratified);
    EXPECT_DOUBLE_EQ(30.0, grouped.comparativeMinutes);
    EXPECT_EQ(Consistency::Consistent, grouped.consistency);

    const ComparativeCheck flat = compareIssueLoss(pointers(attempts), 1, 30.0, kAssumptions);   // grup yok
    EXPECT_FALSE(flat.parts[0].stratified);
    EXPECT_DOUBLE_EQ(55.0, flat.comparativeMinutes);
}

TEST(ComparativeCheckTest, AnalyticsReportCarriesTheCheckWithTheMeasuredMinutes)
{
    // Uçtan uca: AnalyticsService her sorunun raporuna kontrolü ekler; atanan taraf, aynı
    // raporun ölçülmüş dakikasıdır.
    FakeTaskAttemptRepository attempts{[] { return scenario(); }};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const ModuleLossReport report =
        analytics.analyzeModule(1, DateTime(2026, 11, 1), DateTime(2026, 12, 1), kAssumptions);

    const auto issue = std::find_if(report.issues.begin(), report.issues.end(),
                                    [](const IssueLoss& l) { return l.issueId == 1; });
    ASSERT_NE(report.issues.end(), issue);
    EXPECT_DOUBLE_EQ(issue->totals.measuredMinutes, issue->comparative.assignedMinutes);
    EXPECT_DOUBLE_EQ(60.0, issue->comparative.comparativeMinutes);
    // Atanan: 8+10+12+14+16 = 60 dk (yavaş olanlar beklenen 12 dk'nın 1,33 katını aşar);
    // terk edilen deneme yavaş değil, aykırı deneme hesaba girmez -> oran 1, tutarlı.
    EXPECT_DOUBLE_EQ(60.0, issue->comparative.assignedMinutes);
    EXPECT_EQ(Consistency::Consistent, issue->comparative.consistency);
}

TEST(ComparativeCheckTest, InseparableHasItsOwnLabel)
{
    // Tampon 13b: Ayrıştırılamayan sorunun kontrolü "yetersiz veri" ile karışmasın.
    EXPECT_EQ("Belirsiz (birlikte görülüyor)", consistencyName(Consistency::Inseparable));
    EXPECT_NE(consistencyName(Consistency::InsufficientData), consistencyName(Consistency::Inseparable));
}
