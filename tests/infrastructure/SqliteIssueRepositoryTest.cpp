#include "infrastructure/SqliteIssueRepository.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

// Hazırlık artık ham SQL ile değil, yapı repository'siyle yapılıyor.
class SqliteIssueRepositoryTest : public ::testing::Test {
protected:
    SqliteIssueRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
        SqliteStructureRepository structure(db_);
        Organization organization("Demo A.Ş.");
        structure.save(organization);
        Application erp(*organization.id(), "ERP");
        structure.save(erp);
        Module stock(*erp.id(), "Stok");
        Module sales(*erp.id(), "Satış");
        structure.save(stock);
        structure.save(sales);
        stockModuleId_ = *stock.id();
        salesModuleId_ = *sales.id();
    }

    SqliteDatabase db_;
    SqliteIssueRepository repository_;
    std::int64_t stockModuleId_ = 0;
    std::int64_t salesModuleId_ = 0;
};

TEST_F(SqliteIssueRepositoryTest, RoundTripPreservesAllFields)
{
    Issue issue(stockModuleId_, "Stok kaydında zaman aşımı", "performans", RootCause::TeknikHata);
    issue.setSolutionCost(40'000.0);
    issue.setRemediableRatios(0.4, 0.6, 0.8);
    issue.setStatus(IssueStatus::Inceleniyor);
    repository_.save(issue);
    ASSERT_TRUE(issue.id().has_value());

    const auto loaded = repository_.findById(*issue.id());
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(stockModuleId_, loaded->moduleId());
    EXPECT_EQ("Stok kaydında zaman aşımı", loaded->title());
    EXPECT_EQ("performans", loaded->category());
    EXPECT_EQ(RootCause::TeknikHata, loaded->rootCause());
    EXPECT_DOUBLE_EQ(40'000.0, loaded->solutionCost());
    EXPECT_DOUBLE_EQ(0.4, loaded->remediableRatioLow());
    EXPECT_DOUBLE_EQ(0.6, loaded->remediableRatio());
    EXPECT_DOUBLE_EQ(0.8, loaded->remediableRatioHigh());
    EXPECT_EQ(IssueStatus::Inceleniyor, loaded->status());
}

TEST_F(SqliteIssueRepositoryTest, ManagerChangesArePersisted)
{
    // Senaryo: Sorun "teknik hata" sanılıyordu; inceleme sonrası yönetici
    // kök nedeni "eğitim eksiği" olarak düzeltiyor ve sorunu çözüldü işaretliyor.
    Issue issue(stockModuleId_, "Yanlış ekrandan giriş", "veri girişi");
    repository_.save(issue);

    issue.setRootCause(RootCause::EgitimEksigi);
    issue.setStatus(IssueStatus::Cozuldu);
    repository_.save(issue);

    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM issue"));
    const auto loaded = repository_.findById(*issue.id());
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(RootCause::EgitimEksigi, loaded->rootCause());
    EXPECT_EQ(IssueStatus::Cozuldu, loaded->status());
}

TEST_F(SqliteIssueRepositoryTest, FindByModuleFilters)
{
    Issue a(stockModuleId_, "Sorun A", "performans");
    Issue b(salesModuleId_, "Sorun B", "arayüz");
    Issue c(stockModuleId_, "Sorun C", "performans");
    repository_.save(a);
    repository_.save(b);
    repository_.save(c);

    const auto stockIssues = repository_.findByModule(stockModuleId_);
    ASSERT_EQ(2u, stockIssues.size());
    EXPECT_EQ("Sorun A", stockIssues[0].title());
    EXPECT_EQ("Sorun C", stockIssues[1].title());
}

TEST_F(SqliteIssueRepositoryTest, UpdatingMissingIssueThrows)
{
    Issue ghost(stockModuleId_, "Yok", "performans");
    ghost.setId(999);
    EXPECT_THROW(repository_.save(ghost), DatabaseError);
}

TEST_F(SqliteIssueRepositoryTest, IssueForMissingModuleIsRejected)
{
    Issue orphan(12345, "Sahipsiz", "performans");
    EXPECT_THROW(repository_.save(orphan), DatabaseError);
    EXPECT_FALSE(orphan.id().has_value());
}

TEST_F(SqliteIssueRepositoryTest, FindByIdReturnsEmptyWhenMissing)
{
    EXPECT_FALSE(repository_.findById(1).has_value());
}
