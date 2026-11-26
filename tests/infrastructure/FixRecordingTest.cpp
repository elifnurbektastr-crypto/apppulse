// Tampon 20c: "Uygulandı" kaydı: iyileştirme eklenir, sorun çözülür, öncelik listesinden çıkar ve
// Önce / sonra karşılaştırmasına girer. Demonun kendi kopyası üzerinde (diğer testleri etkilemez).

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/FixRecording.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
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
#include <string>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

class FixRecordingTest : public ::testing::Test {
protected:
    FixRecordingTest()
        : db_(apppulse::testing::createSchemaDatabase())
        , demo_(seedDemoScenario(db_))
    {
    }

    DashboardData build()
    {
        const SqliteTaskAttemptRepository attempts(db_);
        const SqliteIssueRepository issues(db_);
        const SqliteStructureRepository structure(db_);
        const SqliteTaskBaselineRepository baselines(db_);
        const ManualBaselineCalculator manual(baselines);
        const MedianBaselineCalculator median;
        const FallbackBaselineCalculator baseline(manual, median);
        const TimeBasedCostCalculator cost;
        const AnalyticsService analytics(attempts, baseline, cost);
        const NetBenefitStrategy strategy;
        const ImprovementPlanner planner(strategy);
        const ScenarioAnalyzer scenarios(analytics);
        const SqliteInterventionRepository interventions(db_);
        const ImpactReportService impact(analytics, attempts, issues, interventions);
        const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
        const Assumptions assumptions = *SqliteAssumptionsRepository(db_).findByOrganization(demo_.organizationId);
        return dashboard.build(demo_.applicationId, std::nullopt, kDemoAnalysisStart, kDemoAnalysisEnd, assumptions);
    }

    std::int64_t issueId(const std::string& title)
    {
        const DashboardData d = build();
        const auto it = std::find_if(d.priorities.begin(), d.priorities.end(),
                                     [&](const DashboardRow& r) { return r.item.title == title; });
        return it == d.priorities.end() ? 0 : it->item.issueId;
    }

    SqliteDatabase db_;
    DemoSummary demo_;
    const DateTime now_ = DateTime(2026, 11, 26, 20, 0);
};

} // namespace

TEST_F(FixRecordingTest, AppliedFixLeavesThePlanAndEntersBeforeAfter)
{
    const std::int64_t id = issueId("Fatura ekranı karmaşık");
    ASSERT_NE(0, id);
    const std::size_t interventionsBefore = build().interventions.size();

    SqliteIssueRepository issues(db_);
    SqliteInterventionRepository interventions(db_);
    const std::int64_t fixId =
        markFixApplied(issues, interventions, id, DateTime(2026, 11, 16), std::string("Ekran sadeleştirildi"), now_);
    EXPECT_GT(fixId, 0);
    EXPECT_EQ(IssueStatus::Cozuldu, issues.findById(id)->status());
    ASSERT_EQ(1u, interventions.findByIssue(id).size());
    EXPECT_EQ("Ekran sadeleştirildi", *interventions.findByIssue(id).front().note());

    const DashboardData after = build();
    EXPECT_EQ(3u, after.priorities.size());   // 4 açık sorundan biri çözüldü
    EXPECT_EQ(0, issueId("Fatura ekranı karmaşık"));
    EXPECT_EQ(interventionsBefore + 1, after.interventions.size());   // Önce / sonra'da görünür
    // Kaybı kaybolmaz: artık "çözülmüş sorunlar" parçasında; toplam aynı.
    double causes = 0.0;
    for (const RootCauseLoss& c : after.lossByRootCause) {
        causes += c.annualizedWeightedLossTl;
    }
    EXPECT_NEAR(after.annualizedWeightedLossTl,
                causes + after.unclassifiedAnnualizedLossTl + after.resolvedAnnualizedLossTl, 1e-6);
}

TEST_F(FixRecordingTest, RejectsUnknownAlreadySolvedAndFutureFixesWithoutWriting)
{
    SqliteIssueRepository issues(db_);
    SqliteInterventionRepository interventions(db_);
    const std::int64_t id = issueId("Sayım ekranı bilinmiyor");
    ASSERT_NE(0, id);

    EXPECT_THROW(markFixApplied(issues, interventions, 999'999, DateTime(2026, 11, 16), std::nullopt, now_),
                 DomainError);
    EXPECT_THROW(markFixApplied(issues, interventions, id, DateTime(2026, 12, 1), std::nullopt, now_), DomainError);
    EXPECT_TRUE(interventions.findByIssue(id).empty());          // gelecek tarih: hiçbir şey yazılmadı
    EXPECT_NE(IssueStatus::Cozuldu, issues.findById(id)->status());

    markFixApplied(issues, interventions, id, DateTime(2026, 11, 16), std::string("   "), now_);
    EXPECT_FALSE(interventions.findByIssue(id).front().note().has_value());   // boş not saklanmaz
    EXPECT_THROW(markFixApplied(issues, interventions, id, DateTime(2026, 11, 20), std::nullopt, now_), DomainError);
    EXPECT_EQ(1u, interventions.findByIssue(id).size());          // ikinci kez kaydedilmedi
}
