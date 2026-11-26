// İş birimi 2 testleri: kök nedene göre öneri ve kök neden değiştirme.

#include "application/IssueClassification.h"
#include "application/RootCauseAdvisor.h"
#include "domain/DomainError.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

#include <set>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::FakeIssueRepository;

// --- RootCauseAdvisor ----------------------------------------------------------------

TEST(RootCauseAdvisorTest, EachRootCauseHasItsOwnAction)
{
    // Ana fikir: Her yavaşlık "kodu düzeltin" demek değildir. Dört neden, dört
    // farklı aksiyon ve dört farklı sorumlu.
    std::set<ActionType> types;
    std::set<std::string> owners;
    for (RootCause cause : kAllRootCauses) {
        const RecommendedAction action = recommendActionFor(cause);
        types.insert(action.type);
        owners.insert(action.owner);
        EXPECT_FALSE(action.title.empty());
        EXPECT_FALSE(action.description.empty());
    }
    EXPECT_EQ(4u, types.size());
    EXPECT_EQ(4u, owners.size());
}

TEST(RootCauseAdvisorTest, MappingMatchesApprovedTable)
{
    EXPECT_EQ(ActionType::FixDefect, recommendActionFor(RootCause::TeknikHata).type);
    EXPECT_EQ("Hatayı düzelt", recommendActionFor(RootCause::TeknikHata).title);
    EXPECT_EQ(ActionType::ImproveInterface, recommendActionFor(RootCause::KullanimZorlugu).type);
    EXPECT_EQ(ActionType::ProvideTraining, recommendActionFor(RootCause::EgitimEksigi).type);
    EXPECT_EQ("Eğitim ver", recommendActionFor(RootCause::EgitimEksigi).title);
    EXPECT_EQ(ActionType::ReviewProcess, recommendActionFor(RootCause::SurecUyumsuzlugu).type);
    EXPECT_EQ("Süreç sahibi (iş birimi)", recommendActionFor(RootCause::SurecUyumsuzlugu).owner);
}

TEST(RootCauseAdvisorTest, OnlyTechnicalErrorIsTechnical)
{
    EXPECT_TRUE(isTechnical(RootCause::TeknikHata));
    EXPECT_FALSE(isTechnical(RootCause::KullanimZorlugu));
    EXPECT_FALSE(isTechnical(RootCause::EgitimEksigi));
    EXPECT_FALSE(isTechnical(RootCause::SurecUyumsuzlugu));
}

TEST(RootCauseAdvisorTest, UndefinedValueIsRejected)
{
    EXPECT_THROW(recommendActionFor(static_cast<RootCause>(99)), DomainError);
}

// --- reclassifyIssue ------------------------------------------------------------------

TEST(IssueClassificationTest, ChangesAndSavesTheRootCause)
{
    // "Teknik hata sanılıyordu; inceleme sonucu eğitim eksiği çıktı."
    Issue issue(1, "Sayım ekranında yanlış giriş", "veri girişi", RootCause::TeknikHata);
    issue.setSolutionCost(40'000.0);
    issue.setId(5);
    FakeIssueRepository repository({issue});

    reclassifyIssue(repository, 5, RootCause::EgitimEksigi);

    const auto saved = repository.findById(5);
    ASSERT_TRUE(saved.has_value());
    EXPECT_EQ(RootCause::EgitimEksigi, saved->rootCause());
    EXPECT_DOUBLE_EQ(40'000.0, saved->solutionCost());   // diğer alanlar korunur
    EXPECT_EQ("Eğitim ver", recommendActionFor(saved->rootCause()).title);
}

TEST(IssueClassificationTest, MissingIssueIsRejected)
{
    FakeIssueRepository repository({});
    EXPECT_THROW(reclassifyIssue(repository, 42, RootCause::EgitimEksigi), DomainError);
}

// --- Tampon 21a: updateIssueEconomics ------------------------------------------------------

TEST(IssueClassificationTest, CostAndRatioAreEditedWithTheCsvSpreadRule)
{
    Issue issue(1, "Fatura ekranı karmaşık", "arayüz", RootCause::KullanimZorlugu);
    issue.setSolutionCost(5'000.0);
    issue.setId(7);
    FakeIssueRepository repository({issue});

    const EconomicsChange change = updateIssueEconomics(repository, 7, 12'000.0, 0.9);
    EXPECT_EQ("Fatura ekranı karmaşık", change.title);
    EXPECT_DOUBLE_EQ(5'000.0, change.oldCost);
    EXPECT_DOUBLE_EQ(12'000.0, change.newCost);
    EXPECT_DOUBLE_EQ(0.5, change.oldRatio);
    EXPECT_DOUBLE_EQ(0.9, change.newRatio);
    const Issue saved = *repository.findById(7);
    EXPECT_DOUBLE_EQ(12'000.0, saved.solutionCost());
    EXPECT_DOUBLE_EQ(0.7, saved.remediableRatioLow());
    EXPECT_DOUBLE_EQ(0.9, saved.remediableRatio());
    EXPECT_DOUBLE_EQ(1.0, saved.remediableRatioHigh());   // 1,1 değil: 0–1'e sıkıştırılır
    EXPECT_EQ(RootCause::KullanimZorlugu, saved.rootCause());   // diğer alanlar korunur
}

TEST(IssueClassificationTest, EmptyFieldStaysAndInvalidValuesAreRejected)
{
    Issue issue(1, "Sayım ekranı", "eğitim", RootCause::EgitimEksigi);
    issue.setSolutionCost(3'000.0);
    issue.setId(8);
    FakeIssueRepository repository({issue});

    updateIssueEconomics(repository, 8, std::nullopt, 0.1);   // yalnızca oran
    EXPECT_DOUBLE_EQ(3'000.0, repository.findById(8)->solutionCost());
    EXPECT_DOUBLE_EQ(0.0, repository.findById(8)->remediableRatioLow());
    EXPECT_THROW(updateIssueEconomics(repository, 8, -1.0, std::nullopt), DomainError);
    EXPECT_THROW(updateIssueEconomics(repository, 8, std::nullopt, 1.5), DomainError);
    EXPECT_THROW(updateIssueEconomics(repository, 99, 1.0, std::nullopt), DomainError);
    EXPECT_DOUBLE_EQ(3'000.0, repository.findById(8)->solutionCost());   // reddedilen değer yazılmadı
    EXPECT_DOUBLE_EQ(0.1, repository.findById(8)->remediableRatio());
}
