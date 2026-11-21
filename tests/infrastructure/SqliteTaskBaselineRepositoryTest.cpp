#include "infrastructure/SqliteTaskBaselineRepository.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

class SqliteTaskBaselineRepositoryTest : public ::testing::Test {
protected:
    SqliteTaskBaselineRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
        SqliteStructureRepository structure(db_);
        Organization organization("Demo A.Ş.");
        structure.save(organization);
        Application erp(*organization.id(), "ERP");
        structure.save(erp);
        Module stock(*erp.id(), "Stok");
        structure.save(stock);
        moduleId_ = *stock.id();
    }

    SqliteDatabase db_;
    SqliteTaskBaselineRepository repository_;
    std::int64_t moduleId_ = 0;
};

TEST_F(SqliteTaskBaselineRepositoryTest, SaveAndFind)
{
    repository_.save(TaskBaseline(moduleId_, "stok_guncelleme", 12.0, BaselineMethod::Manuel));

    const auto found = repository_.find(moduleId_, "stok_guncelleme");
    ASSERT_TRUE(found.has_value());
    EXPECT_DOUBLE_EQ(12.0, found->expectedMinutes());
    EXPECT_EQ(BaselineMethod::Manuel, found->method());

    EXPECT_FALSE(repository_.find(moduleId_, "fatura_kesme").has_value());
}

TEST_F(SqliteTaskBaselineRepositoryTest, SavingSameKeyOverwrites)
{
    repository_.save(TaskBaseline(moduleId_, "stok_guncelleme", 12.0, BaselineMethod::Manuel));
    repository_.save(TaskBaseline(moduleId_, "stok_guncelleme", 15.0, BaselineMethod::Manuel));

    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM task_baseline"));
    EXPECT_DOUBLE_EQ(15.0, repository_.find(moduleId_, "stok_guncelleme")->expectedMinutes());
}

TEST_F(SqliteTaskBaselineRepositoryTest, FindByModuleListsAllTaskTypes)
{
    repository_.save(TaskBaseline(moduleId_, "stok_guncelleme", 12.0, BaselineMethod::Manuel));
    repository_.save(TaskBaseline(moduleId_, "fatura_kesme", 8.0, BaselineMethod::Medyan));

    const auto all = repository_.findByModule(moduleId_);
    ASSERT_EQ(2u, all.size());
    EXPECT_EQ("fatura_kesme", all[0].taskType());   // iş türüne göre sıralı
    EXPECT_EQ("stok_guncelleme", all[1].taskType());
}

TEST_F(SqliteTaskBaselineRepositoryTest, RemoveDeletesAndIsSafeWhenMissing)
{
    repository_.save(TaskBaseline(moduleId_, "stok_guncelleme", 12.0, BaselineMethod::Manuel));
    repository_.remove(moduleId_, "stok_guncelleme");
    EXPECT_FALSE(repository_.find(moduleId_, "stok_guncelleme").has_value());

    EXPECT_NO_THROW(repository_.remove(moduleId_, "stok_guncelleme"));   // ikinci kez: sorun yok
}

TEST_F(SqliteTaskBaselineRepositoryTest, BaselineForMissingModuleIsRejected)
{
    EXPECT_THROW(repository_.save(TaskBaseline(9999, "stok_guncelleme", 12.0, BaselineMethod::Manuel)),
                 DatabaseError);
}
