#include "infrastructure/SqliteStructureRepository.h"

#include "infrastructure/DatabaseError.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

class SqliteStructureRepositoryTest : public ::testing::Test {
protected:
    SqliteStructureRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
    }

    SqliteDatabase db_;
    SqliteStructureRepository repository_;
};

TEST_F(SqliteStructureRepositoryTest, BuildsTheWholeTreeWithoutSql)
{
    // Kurum -> uygulama -> modül zinciri, yalnızca domain nesneleriyle.
    // Her save'den sonra atanan id, bir alt kaydın üst kimliği olarak kullanılıyor.
    Organization organization("Demo Lojistik A.Ş.");
    repository_.save(organization);

    Application erp(*organization.id(), "ERP", 2'500'000.0);
    repository_.save(erp);

    Module stock(*erp.id(), "Stok");
    Module sales(*erp.id(), "Satış");
    repository_.save(stock);
    repository_.save(sales);

    const auto modules = repository_.findModulesByApplication(*erp.id());
    ASSERT_EQ(2u, modules.size());
    EXPECT_EQ("Stok", modules[0].name());
    EXPECT_EQ("Satış", modules[1].name());
    EXPECT_EQ(stock.id(), modules[0].id());
}

TEST_F(SqliteStructureRepositoryTest, RoundTripPreservesFields)
{
    Organization organization("Demo A.Ş.");
    repository_.save(organization);
    Application withCost(*organization.id(), "ERP", 2'500'000.0);
    Application withoutCost(*organization.id(), "CRM");
    repository_.save(withCost);
    repository_.save(withoutCost);

    const auto loadedOrganization = repository_.findOrganization(*organization.id());
    ASSERT_TRUE(loadedOrganization.has_value());
    EXPECT_EQ("Demo A.Ş.", loadedOrganization->name());

    const auto loadedWithCost = repository_.findApplication(*withCost.id());
    ASSERT_TRUE(loadedWithCost.has_value());
    EXPECT_EQ(*organization.id(), loadedWithCost->organizationId());
    EXPECT_EQ(2'500'000.0, loadedWithCost->investmentCost());

    // NULL yatırım tutarı, NULL olarak geri gelmeli (0 değil).
    const auto loadedWithoutCost = repository_.findApplication(*withoutCost.id());
    ASSERT_TRUE(loadedWithoutCost.has_value());
    EXPECT_FALSE(loadedWithoutCost->investmentCost().has_value());
}

TEST_F(SqliteStructureRepositoryTest, ModuleAnnualVolumeRoundTripsIncludingNull)
{
    // Tampon 14b: yıllık işlem sayısı kaydedilir, güncellenir, silinir (NULL, 0 değil).
    Organization organization("Demo A.Ş.");
    repository_.save(organization);
    Application app(*organization.id(), "ERP");
    repository_.save(app);
    Module module(*app.id(), "Stok");
    repository_.save(module);
    EXPECT_FALSE(repository_.findModule(*module.id())->annualAttemptVolume().has_value());

    module.setAnnualAttemptVolume(2'730.0);
    repository_.save(module);
    EXPECT_EQ(2'730.0, repository_.findModule(*module.id())->annualAttemptVolume());

    module.setAnnualAttemptVolume(std::nullopt);
    repository_.save(module);
    EXPECT_FALSE(repository_.findModule(*module.id())->annualAttemptVolume().has_value());
}

TEST_F(SqliteStructureRepositoryTest, SavingExistingRecordUpdatesIt)
{
    Organization organization("Demo A.Ş.");
    repository_.save(organization);
    Application erp(*organization.id(), "ERP");
    repository_.save(erp);

    // Yönetici yatırım tutarını sonradan giriyor (yatırım sızıntısı için).
    erp.setInvestmentCost(1'800'000.0);
    repository_.save(erp);

    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM application"));   // yeni satır EKLENMEDİ
    EXPECT_EQ(1'800'000.0, repository_.findApplication(*erp.id())->investmentCost());
}

TEST_F(SqliteStructureRepositoryTest, UpdatingMissingRecordThrows)
{
    Organization ghost("Hayalet A.Ş.");
    ghost.setId(999);   // veritabanında olmayan id
    EXPECT_THROW(repository_.save(ghost), DatabaseError);
}

TEST_F(SqliteStructureRepositoryTest, ListsAreFilteredByParent)
{
    Organization first("Birinci A.Ş.");
    Organization second("İkinci A.Ş.");
    repository_.save(first);
    repository_.save(second);
    Application a1(*first.id(), "ERP");
    Application a2(*second.id(), "ERP");   // farklı kurumda aynı ad serbest
    repository_.save(a1);
    repository_.save(a2);

    EXPECT_EQ(2u, repository_.findAllOrganizations().size());
    const auto apps = repository_.findApplicationsByOrganization(*first.id());
    ASSERT_EQ(1u, apps.size());
    EXPECT_EQ(a1.id(), apps[0].id());
}

TEST_F(SqliteStructureRepositoryTest, DatabaseConstraintsStillApply)
{
    // Domain kurallarının yakalayamadığı, ancak veritabanının bildiği kurallar:
    //  - Kurum adı benzersiz (UNIQUE)
    //  - Modülün bağlandığı uygulama var olmalı (FOREIGN KEY)
    Organization organization("Demo A.Ş.");
    repository_.save(organization);

    Organization duplicate("Demo A.Ş.");
    try {
        repository_.save(duplicate);
        FAIL() << "UNIQUE ihlali bekleniyordu";
    } catch (const DatabaseError& e) {
        EXPECT_TRUE(e.isConstraintViolation()) << e.what();
    }
    EXPECT_FALSE(duplicate.id().has_value());   // başarısız kayıt id almaz

    Module orphan(12345, "Stok");
    EXPECT_THROW(repository_.save(orphan), DatabaseError);
}

TEST_F(SqliteStructureRepositoryTest, FindReturnsEmptyWhenMissing)
{
    EXPECT_FALSE(repository_.findOrganization(1).has_value());
    EXPECT_FALSE(repository_.findApplication(1).has_value());
    EXPECT_FALSE(repository_.findModule(1).has_value());
    EXPECT_TRUE(repository_.findAllOrganizations().empty());
}
