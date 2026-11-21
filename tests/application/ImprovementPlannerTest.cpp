// Önceliklendirme testleri. Ana senaryo, 5c planındaki A/B/C tablosu:
//
//   Sorun  Yıllık kayıp  Oran  Tasarruf  Maliyet  Net fayda
//   A (1)  120.000       0,5   60.000    40.000    20.000
//   B (2)   50.000       0,7   35.000     5.000    30.000   <- en öncelikli
//   C (3)   20.000       0,5   10.000    15.000    -5.000   <- önerilmez
//
// Ürünün ana mesajı: En PAHALI sorun (A) en ÖNCELİKLİ olan değil.

#include "application/ImprovementPlanner.h"

#include "application/NetBenefitStrategy.h"
#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;

namespace {

constexpr std::int64_t kModule = 1;

Issue makeIssue(std::int64_t id, const std::string& title, double ratio, double cost,
                IssueStatus status = IssueStatus::Acik)
{
    Issue issue(kModule, title, "genel");
    issue.setRemediableRatios(0.0, ratio, 1.0);
    issue.setSolutionCost(cost);
    issue.setStatus(status);
    issue.setId(id);
    return issue;
}

// Sorun no -> yıllık ağırlıklı kayıp verilerek elle kurulmuş rapor.
ModuleLossReport makeReport(const std::vector<std::pair<std::int64_t, double>>& annualLosses,
                            double unclassifiedAnnual = 0.0)
{
    ModuleLossReport report(kModule, DateTime::parse("2026-11-01T00:00:00"),
                            DateTime::parse("2026-12-01T00:00:00"));
    for (const auto& [issueId, annual] : annualLosses) {
        IssueLoss loss;
        loss.issueId = issueId;
        loss.totals.annualizedWeightedCostTl = annual;
        report.issues.push_back(loss);
    }
    report.unclassified.annualizedWeightedCostTl = unclassifiedAnnual;
    return report;
}

std::vector<Issue> abcIssues()
{
    return {makeIssue(1, "A: Stok kaydında zaman aşımı", 0.5, 40'000.0),
            makeIssue(2, "B: Fatura ekranı karmaşık", 0.7, 5'000.0),
            makeIssue(3, "C: Rapor yavaş", 0.5, 15'000.0)};
}

ModuleLossReport abcReport()
{
    return makeReport({{1, 120'000.0}, {2, 50'000.0}, {3, 20'000.0}});
}

} // namespace

// --- NetBenefitStrategy -----------------------------------------------------------

TEST(NetBenefitStrategyTest, ScoreIsSavingsMinusSolutionCost)
{
    const NetBenefitStrategy strategy;
    const Issue b = makeIssue(2, "B", 0.7, 5'000.0);
    EXPECT_DOUBLE_EQ(35'000.0, expectedAnnualSavingsTl(b, 50'000.0));
    EXPECT_DOUBLE_EQ(30'000.0, strategy.score(b, 50'000.0));
}

TEST(NetBenefitStrategyTest, NegativeLossIsRejected)
{
    const NetBenefitStrategy strategy;
    EXPECT_THROW(strategy.score(makeIssue(1, "A", 0.5, 0.0), -1.0), DomainError);
}

// --- ImprovementPlanner: ana senaryo -------------------------------------------------

TEST(ImprovementPlannerTest, MostExpensiveIsNotNecessarilyFirst)
{
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(abcReport(), abcIssues());

    ASSERT_EQ(3u, plan.items.size());
    EXPECT_EQ(2, plan.items[0].issueId);   // B: 30.000
    EXPECT_EQ(1, plan.items[1].issueId);   // A: 20.000 (kaybı en büyük olmasına rağmen 2.)
    EXPECT_EQ(3, plan.items[2].issueId);   // C: -5.000
}

TEST(ImprovementPlannerTest, RowsCarryTheWholeCalculation)
{
    // Panel her satırda hesabın tüm adımlarını gösterebilmeli (şeffaflık).
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    // DİKKAT: Planı önce bir değişkende tutuyoruz. "const auto& b = planner.plan(...).items[0];"
    // yazmak SARKAN REFERANS olurdu: plan() geçici bir nesne döndürür ve satır bitince
    // yok edilir; b artık var olmayan belleği gösterir (bu testin ilk hâli tam olarak
    // bu yüzden anlamsız sayılar okumuştu). Geçici nesnenin ömrü yalnızca referans
    // DOĞRUDAN ona bağlanırsa uzar; ".items[0]" ile parçasına bağlanınca uzamaz.
    const ImprovementPlan plan = planner.plan(abcReport(), abcIssues());
    const ImprovementRecommendation& b = plan.items[0];

    EXPECT_EQ("B: Fatura ekranı karmaşık", b.title);
    EXPECT_DOUBLE_EQ(50'000.0, b.annualizedWeightedLossTl);
    EXPECT_DOUBLE_EQ(0.7, b.remediableRatio);
    EXPECT_DOUBLE_EQ(35'000.0, b.expectedAnnualSavingsTl);
    EXPECT_DOUBLE_EQ(5'000.0, b.solutionCostTl);
    EXPECT_DOUBLE_EQ(30'000.0, b.score);
    EXPECT_TRUE(b.recommended);
    EXPECT_FALSE(b.solutionCostMissing);
}

TEST(ImprovementPlannerTest, NegativeNetBenefitStaysButIsNotRecommended)
{
    // Karar 3: Listeden çıkarılmaz, en alta düşer, "önerilmez".
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(abcReport(), abcIssues());   // sarkan referans olmasın
    const ImprovementRecommendation& c = plan.items[2];

    EXPECT_EQ(3, c.issueId);
    EXPECT_DOUBLE_EQ(-5'000.0, c.score);
    EXPECT_FALSE(c.recommended);
}

// --- Onaylanan kurallar -------------------------------------------------------------

TEST(ImprovementPlannerTest, UnclassifiedLossIsCarriedSeparately)
{
    // Karar 1: Sınıflandırılmamış kayıp plana girmez ama kaybolmaz.
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(makeReport({{1, 120'000.0}}, 80'000.0), abcIssues());

    EXPECT_DOUBLE_EQ(80'000.0, plan.unclassifiedAnnualizedLossTl);
    EXPECT_EQ(3u, plan.items.size());   // yalnızca gerçek sorunlar
}

TEST(ImprovementPlannerTest, SolvedIssuesAreExcluded)
{
    // Karar 2: COZULDU plana girmez; INCELENIYOR girer.
    std::vector<Issue> issues = abcIssues();
    issues[1].setStatus(IssueStatus::Cozuldu);       // B çözüldü
    issues[0].setStatus(IssueStatus::Inceleniyor);   // A inceleniyor

    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(abcReport(), issues);

    ASSERT_EQ(2u, plan.items.size());
    EXPECT_EQ(1, plan.items[0].issueId);
    EXPECT_EQ(IssueStatus::Inceleniyor, plan.items[0].status);
    EXPECT_EQ(3, plan.items[1].issueId);
}

TEST(ImprovementPlannerTest, OpenIssueWithoutMeasuredLossIsListed)
{
    // Karar 4: Dönemde kaybı yok -> kayıp 0, net fayda = -maliyet, önerilmez.
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(makeReport({}), {makeIssue(7, "Sessiz sorun", 0.5, 2'000.0)});

    ASSERT_EQ(1u, plan.items.size());
    EXPECT_DOUBLE_EQ(0.0, plan.items[0].annualizedWeightedLossTl);
    EXPECT_DOUBLE_EQ(-2'000.0, plan.items[0].score);
    EXPECT_FALSE(plan.items[0].recommended);
}

TEST(ImprovementPlannerTest, ZeroSolutionCostIsFlagged)
{
    // Karar 5: Maliyeti 0 olan sorun yapay olarak en üste çıkabilir; uyarı taşımalı.
    std::vector<Issue> issues = abcIssues();
    issues.push_back(makeIssue(4, "D: Maliyeti girilmemiş", 0.5, 0.0));

    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(makeReport({{1, 120'000.0}, {2, 50'000.0}, {3, 20'000.0},
                                                          {4, 70'000.0}}), issues);

    EXPECT_EQ(4, plan.items[0].issueId);              // 35.000 net fayda ile en üstte...
    EXPECT_TRUE(plan.items[0].solutionCostMissing);   // ...ama uyarıyla
    EXPECT_FALSE(plan.items[1].solutionCostMissing);
}

TEST(ImprovementPlannerTest, TiesAreBrokenByLossThenIssueNumber)
{
    // Karar 6: Aynı net fayda -> yıllık kaybı büyük olan önce; o da eşitse küçük numara önce.
    // Dördünün de net faydası 10.000:
    //   #5: 40.000 × 0,5 - 10.000   (kayıp 40.000)  -> kaybı en büyük, ilk
    //   #6: 20.000 × 1,0 - 10.000   (kayıp 20.000)
    //   #8: 20.000 × 0,5 - 0        (kayıp 20.000)
    //   #9: 20.000 × 0,5 - 0        (kayıp 20.000)
    //   #6, #8, #9 kayıpta da eşit -> numara sırası: 6, 8, 9
    // Listeyi bilerek karışık sırada veriyoruz; sonuç girdi sırasına bağlı olmamalı.
    std::vector<Issue> issues = {makeIssue(9, "dokuz", 0.5, 0.0), makeIssue(6, "altı", 1.0, 10'000.0),
                                 makeIssue(8, "sekiz", 0.5, 0.0), makeIssue(5, "beş", 0.5, 10'000.0)};
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(
        makeReport({{5, 40'000.0}, {6, 20'000.0}, {8, 20'000.0}, {9, 20'000.0}}), issues);

    ASSERT_EQ(4u, plan.items.size());
    EXPECT_EQ(5, plan.items[0].issueId);
    EXPECT_EQ(6, plan.items[1].issueId);
    EXPECT_EQ(8, plan.items[2].issueId);
    EXPECT_EQ(9, plan.items[3].issueId);
}

TEST(ImprovementPlannerTest, InvalidIssuesAreRejected)
{
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);

    const Issue unsaved(kModule, "Kaydedilmemiş", "genel");                // id yok
    EXPECT_THROW(planner.plan(makeReport({}), {unsaved}), DomainError);

    Issue otherModule(2, "Başka modül", "genel");
    otherModule.setId(10);
    EXPECT_THROW(planner.plan(makeReport({}), {otherModule}), DomainError);
}

// --- İş birimi 2: kök nedene göre aksiyon -------------------------------------------

TEST(ImprovementPlannerTest, ActionFollowsRootCauseButScoreDoesNot)
{
    // Onaylanan karar 2: Kök neden NE yapılacağını değiştirir, ÖNCELİĞİ değiştirmez.
    std::vector<Issue> issues = {makeIssue(1, "A", 0.5, 40'000.0)};   // varsayılan: teknik hata
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan before = planner.plan(makeReport({{1, 120'000.0}}), issues);

    issues[0].setRootCause(RootCause::EgitimEksigi);   // inceleme sonrası: eğitim eksiği
    const ImprovementPlan after = planner.plan(makeReport({{1, 120'000.0}}), issues);

    EXPECT_EQ(ActionType::FixDefect, before.items[0].action.type);
    EXPECT_EQ(ActionType::ProvideTraining, after.items[0].action.type);
    EXPECT_EQ("Eğitim ver", after.items[0].action.title);
    EXPECT_DOUBLE_EQ(before.items[0].score, after.items[0].score);
}

// --- Strateji değiştirilebilir ----------------------------------------------------

TEST(ImprovementPlannerTest, DifferentStrategyChangesTheOrderWithoutChangingThePlanner)
{
    // "En yüksek kayıp önce" diyen basit bir strateji: Planlayıcıya dokunmadan
    // farklı bir öncelik ölçütü. Strategy deseninin faydası tam olarak bu.
    class HighestLossFirst final : public IPrioritizationStrategy {
    public:
        double score(const Issue& /*issue*/, double annualLoss) const override { return annualLoss; }
    };

    const HighestLossFirst strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(abcReport(), abcIssues());

    EXPECT_EQ(1, plan.items[0].issueId);   // A artık ilk: 120.000
    EXPECT_EQ(2, plan.items[1].issueId);
    EXPECT_EQ(3, plan.items[2].issueId);

    // İş birimi 4, karar 4: "Önerilir" stratejiden bağımsız. C'nin puanı bu stratejide
    // pozitif (20.000), ama ilk yıl net faydası negatif (-5.000) -> önerilmez.
    EXPECT_GT(plan.items[2].score, 0.0);
    EXPECT_FALSE(plan.items[2].recommended);
}

// --- İş birimi 4: geri ödeme ----------------------------------------------------------

TEST(ImprovementPlannerTest, EachRowCarriesItsPayback)
{
    // B: 5.000 / (35.000 / 12) = 1,714 ay    C: 15.000 / (10.000 / 12) = 18 ay
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ImprovementPlan plan = planner.plan(abcReport(), abcIssues());

    EXPECT_EQ(PaybackKind::Months, plan.items[0].payback.kind);
    EXPECT_NEAR(5'000.0 / (35'000.0 / 12.0), plan.items[0].payback.months, 1e-9);
    EXPECT_DOUBLE_EQ(18.0, plan.items[2].payback.months);   // önerilmez ama 18 ayda geri öder
}
