#include "infrastructure/SqliteAssumptionsRepository.h"

#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

class SqliteAssumptionsRepositoryTest : public ::testing::Test {
protected:
    SqliteAssumptionsRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
        SqliteStructureRepository structure(db_);
        Organization organization("Demo A.Ş.");
        structure.save(organization);
        organizationId_ = *organization.id();
    }

    SqliteDatabase db_;
    SqliteAssumptionsRepository repository_;
    std::int64_t organizationId_ = 0;
};

TEST_F(SqliteAssumptionsRepositoryTest, MissingAssumptionsAreEmptyNotDefaulted)
{
    // Saatlik maliyet girilmemişse uydurma bir değer DÖNMEMELİ.
    EXPECT_FALSE(repository_.findByOrganization(organizationId_).has_value());
}

TEST_F(SqliteAssumptionsRepositoryTest, RoundTripPreservesEverything)
{
    Assumptions assumptions(350.0);
    assumptions.setMinutesPerRetry(4.0);
    assumptions.setSlownessThreshold(1.5);
    assumptions.setConfidenceDelta(0.15);
    assumptions.setOutlierMaxMinutes(300.0);
    assumptions.setConfidenceWeight(DataSource::CalisanBildirimi, 0.7);
    repository_.save(organizationId_, assumptions);

    const auto loaded = repository_.findByOrganization(organizationId_);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_DOUBLE_EQ(350.0, loaded->hourlyCost());
    EXPECT_DOUBLE_EQ(4.0, loaded->minutesPerRetry());
    EXPECT_DOUBLE_EQ(1.5, loaded->slownessThreshold());
    EXPECT_DOUBLE_EQ(0.15, loaded->confidenceDelta());
    EXPECT_DOUBLE_EQ(300.0, loaded->outlierMaxMinutes());
    EXPECT_DOUBLE_EQ(0.7, loaded->confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_DOUBLE_EQ(0.9, loaded->confidenceWeight(DataSource::Otomatik));   // değiştirilmeyen
}

TEST_F(SqliteAssumptionsRepositoryTest, SavingAgainUpdatesInsteadOfDuplicating)
{
    Assumptions assumptions(300.0);
    repository_.save(organizationId_, assumptions);

    assumptions.setHourlyCost(400.0);
    assumptions.setConfidenceWeight(DataSource::Otomatik, 0.8);
    repository_.save(organizationId_, assumptions);   // UPSERT

    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM assumption"));
    EXPECT_EQ(5, queryInt(db_, "SELECT COUNT(*) FROM confidence_weight"));   // her kaynak bir satır (+ şüpheli kaçış)

    const auto loaded = repository_.findByOrganization(organizationId_);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_DOUBLE_EQ(400.0, loaded->hourlyCost());
    EXPECT_DOUBLE_EQ(0.8, loaded->confidenceWeight(DataSource::Otomatik));
}

TEST_F(SqliteAssumptionsRepositoryTest, MissingWeightRowFallsBackToDefault)
{
    Assumptions assumptions(300.0);
    assumptions.setConfidenceWeight(DataSource::YoneticiTahmini, 0.2);
    repository_.save(organizationId_, assumptions);
    db_.execute("DELETE FROM confidence_weight WHERE data_source = 'YONETICI_TAHMINI';");

    const auto loaded = repository_.findByOrganization(organizationId_);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_DOUBLE_EQ(Assumptions::kDefaultWeightYoneticiTahmini,
                     loaded->confidenceWeight(DataSource::YoneticiTahmini));
}

TEST_F(SqliteAssumptionsRepositoryTest, UnknownOrganizationIsRejectedAndNothingIsWritten)
{
    // Yabancı anahtar ihlali + transaction: Hiçbir tabloya yarım kayıt kalmamalı.
    EXPECT_THROW(repository_.save(999, Assumptions(300.0)), DatabaseError);
    EXPECT_EQ(0, queryInt(db_, "SELECT COUNT(*) FROM assumption"));
    EXPECT_EQ(0, queryInt(db_, "SELECT COUNT(*) FROM confidence_weight"));
}
