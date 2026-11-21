#include "infrastructure/SqliteInterventionRepository.h"

#include "domain/DomainError.h"
#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;

class SqliteInterventionRepositoryTest : public ::testing::Test {
protected:
    SqliteInterventionRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
        SqliteStructureRepository structure(db_);
        Organization organization("Demo A.Ş.");
        structure.save(organization);
        Application erp(*organization.id(), "ERP");
        structure.save(erp);
        Module stock(*erp.id(), "Stok");
        Module shipping(*erp.id(), "Sevkiyat");
        structure.save(stock);
        structure.save(shipping);
        stockModuleId_ = *stock.id();
        shippingModuleId_ = *shipping.id();

        SqliteIssueRepository issues(db_);
        Issue barcode(shippingModuleId_, "Barkod okuyucu hatası", "donanım");
        Issue timeout(stockModuleId_, "Zaman aşımı", "performans");
        issues.save(barcode);
        issues.save(timeout);
        barcodeIssueId_ = *barcode.id();
        timeoutIssueId_ = *timeout.id();
    }

    SqliteDatabase db_;
    SqliteInterventionRepository repository_;
    std::int64_t stockModuleId_ = 0;
    std::int64_t shippingModuleId_ = 0;
    std::int64_t barcodeIssueId_ = 0;
    std::int64_t timeoutIssueId_ = 0;
};

TEST_F(SqliteInterventionRepositoryTest, SaveAndFindByIssue)
{
    Intervention fix(barcodeIssueId_, DateTime(2026, 11, 9), std::string("Sürücü güncellendi"));
    repository_.save(fix);
    ASSERT_TRUE(fix.id().has_value());

    const auto found = repository_.findByIssue(barcodeIssueId_);
    ASSERT_EQ(1u, found.size());
    EXPECT_EQ(DateTime(2026, 11, 9), found[0].appliedAt());
    EXPECT_EQ("Sürücü güncellendi", found[0].note());
    EXPECT_EQ(fix.id(), found[0].id());
}

TEST_F(SqliteInterventionRepositoryTest, NullNoteRoundTrips)
{
    Intervention fix(barcodeIssueId_, DateTime(2026, 11, 9));
    repository_.save(fix);
    EXPECT_FALSE(repository_.findByIssue(barcodeIssueId_)[0].note().has_value());
}

TEST_F(SqliteInterventionRepositoryTest, FindByModuleJoinsThroughIssuesAndSortsByDate)
{
    Intervention later(barcodeIssueId_, DateTime(2026, 11, 20));
    Intervention earlier(barcodeIssueId_, DateTime(2026, 11, 9));
    Intervention otherModule(timeoutIssueId_, DateTime(2026, 11, 1));
    repository_.save(later);
    repository_.save(earlier);
    repository_.save(otherModule);

    const auto shipping = repository_.findByModule(shippingModuleId_);
    ASSERT_EQ(2u, shipping.size());
    EXPECT_EQ(DateTime(2026, 11, 9), shipping[0].appliedAt());   // tarihe göre sıralı
    EXPECT_EQ(DateTime(2026, 11, 20), shipping[1].appliedAt());
    EXPECT_EQ(1u, repository_.findByModule(stockModuleId_).size());
}

TEST_F(SqliteInterventionRepositoryTest, SavedRecordsAreNotRewritten)
{
    // İyileştirme kaydı bir ölçüm gibidir: Kaydedildikten sonra değiştirilmez.
    Intervention fix(barcodeIssueId_, DateTime(2026, 11, 9));
    repository_.save(fix);
    EXPECT_THROW(repository_.save(fix), DomainError);
}

TEST_F(SqliteInterventionRepositoryTest, InterventionForMissingIssueIsRejected)
{
    Intervention orphan(9999, DateTime(2026, 11, 9));
    EXPECT_THROW(repository_.save(orphan), DatabaseError);
}
