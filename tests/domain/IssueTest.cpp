#include "domain/Issue.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;

namespace {
Issue makeIssue()
{
    return Issue(1, "Stok kaydında zaman aşımı", "performans");
}
} // namespace

TEST(IssueTest, DefaultsMatchDatabaseSchema)
{
    const Issue issue = makeIssue();
    EXPECT_EQ("Stok kaydında zaman aşımı", issue.title());
    EXPECT_EQ("performans", issue.category());
    EXPECT_EQ(RootCause::TeknikHata, issue.rootCause());   // şema DEFAULT 'TEKNIK_HATA'
    EXPECT_EQ(IssueStatus::Acik, issue.status());          // şema DEFAULT 'ACIK'
    EXPECT_DOUBLE_EQ(0.0, issue.solutionCost());
    EXPECT_DOUBLE_EQ(0.3, issue.remediableRatioLow());
    EXPECT_DOUBLE_EQ(0.5, issue.remediableRatio());
    EXPECT_DOUBLE_EQ(0.7, issue.remediableRatioHigh());
    EXPECT_FALSE(issue.id().has_value());
}

TEST(IssueTest, RootCauseCanBeGivenOrChanged)
{
    Issue issue(1, "Ekran karmaşık", "arayüz", RootCause::KullanimZorlugu);
    EXPECT_EQ(RootCause::KullanimZorlugu, issue.rootCause());

    issue.setRootCause(RootCause::EgitimEksigi);
    EXPECT_EQ(RootCause::EgitimEksigi, issue.rootCause());
}

TEST(IssueTest, SolutionCostMustBeNonNegative)
{
    Issue issue = makeIssue();
    issue.setSolutionCost(50000.0);
    EXPECT_DOUBLE_EQ(50000.0, issue.solutionCost());
    EXPECT_THROW(issue.setSolutionCost(-1.0), DomainError);
}

TEST(IssueTest, RatiosCanBeShiftedInOneStep)
{
    // (0.3, 0.5, 0.7) -> (0.8, 0.9, 1.0): Tek setter sayesinde ara adımda
    // kural bozulmadan aralık tamamen kaydırılabiliyor.
    Issue issue = makeIssue();
    issue.setRemediableRatios(0.8, 0.9, 1.0);
    EXPECT_DOUBLE_EQ(0.8, issue.remediableRatioLow());
    EXPECT_DOUBLE_EQ(0.9, issue.remediableRatio());
    EXPECT_DOUBLE_EQ(1.0, issue.remediableRatioHigh());
}

TEST(IssueTest, EqualRatiosAreAllowed)
{
    // Kesin bilinen bir oran için üç senaryo aynı olabilir (low = ratio = high).
    Issue issue = makeIssue();
    EXPECT_NO_THROW(issue.setRemediableRatios(0.6, 0.6, 0.6));
}

TEST(IssueTest, RejectsWrongOrderOrOutOfRangeRatios)
{
    Issue issue = makeIssue();
    EXPECT_THROW(issue.setRemediableRatios(0.6, 0.5, 0.7), DomainError);   // low > expected
    EXPECT_THROW(issue.setRemediableRatios(0.3, 0.8, 0.7), DomainError);   // expected > high
    EXPECT_THROW(issue.setRemediableRatios(-0.1, 0.5, 0.7), DomainError);
    EXPECT_THROW(issue.setRemediableRatios(0.3, 0.5, 1.2), DomainError);
}

TEST(IssueTest, FailedRatioChangeKeepsAllOldValues)
{
    Issue issue = makeIssue();
    EXPECT_THROW(issue.setRemediableRatios(0.9, 0.5, 0.7), DomainError);
    // Hiçbiri değişmemeli (yarım güncelleme yok).
    EXPECT_DOUBLE_EQ(0.3, issue.remediableRatioLow());
    EXPECT_DOUBLE_EQ(0.5, issue.remediableRatio());
    EXPECT_DOUBLE_EQ(0.7, issue.remediableRatioHigh());
}

TEST(IssueTest, RejectsBlankTitleOrCategory)
{
    EXPECT_THROW(Issue(1, "", "performans"), DomainError);
    EXPECT_THROW(Issue(1, "Zaman aşımı", "  "), DomainError);
    EXPECT_THROW(Issue(0, "Zaman aşımı", "performans"), DomainError);
}
