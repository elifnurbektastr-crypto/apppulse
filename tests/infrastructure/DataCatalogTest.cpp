// Tampon 21c: Veri kaynağı listesi, verideki aylar, kurum silme ve şema 4 -> 5 yerinde yükseltme.

#include "application/AnalysisPeriod.h"
#include "infrastructure/CsvImport.h"
#include "infrastructure/CsvImporter.h"
#include "infrastructure/DataCatalog.h"
#include "infrastructure/DatabaseError.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteStatement.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

std::int64_t count(SqliteDatabase& db, const std::string& sql)
{
    SqliteStatement q(db, sql);
    q.step();
    return q.getInt64(0);
}

ImportData example()
{
    return readImportFolder(std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "import" / "ornek");
}

} // namespace

TEST(DataCatalogTest, MonthsInDataMarkPartialMonths)
{
    // Veri 14 Eylül – 20 Kasım: Eylül ve Kasım kısmi, Ekim tam.
    const std::vector<AnalysisPeriod> months = monthsInData(DateTime(2026, 9, 14, 9), DateTime(2026, 11, 20, 17));
    ASSERT_EQ(3u, months.size());
    EXPECT_EQ(DateTime(2026, 9, 1), months[0].start);
    EXPECT_FALSE(months[0].fullMonth);
    EXPECT_EQ(DateTime(2026, 10, 1), months[1].start);
    EXPECT_EQ(DateTime(2026, 11, 1), months[1].end);
    EXPECT_TRUE(months[1].fullMonth);
    EXPECT_FALSE(months[2].fullMonth);
    // Ay kenarındaki hafta sonu hoşgörüsü (3 gün): 2 Kasım – 28 Kasım tam ay sayılır.
    EXPECT_TRUE(monthsInData(DateTime(2026, 11, 2), DateTime(2026, 11, 28))[0].fullMonth);
    // Yıl geçişi.
    EXPECT_EQ(3u, monthsInData(DateTime(2026, 11, 20), DateTime(2027, 1, 5)).size());
}

TEST(DataCatalogTest, ListsDemoAndImportsWithSimulationFlag)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const ImportData data = example();
    ASSERT_TRUE(data.ok());
    const ImportSummary real = importIntoDatabase(db, data, "gercek", demo.organizationId, "CSV", false);
    const ImportSummary sim = importIntoDatabase(db, data, "sim", demo.organizationId, "CSV", true);

    const std::vector<DataSourceInfo> sources = listDataSources(db);
    ASSERT_EQ(3u, sources.size());
    EXPECT_EQ(demo.organizationId, sources[0].organizationId);
    EXPECT_TRUE(sources[0].simulated);
    EXPECT_EQ(real.organizationId, sources[1].organizationId);
    EXPECT_FALSE(sources[1].simulated);
    EXPECT_TRUE(sources[2].simulated);
    EXPECT_EQ(static_cast<std::int64_t>(data.attempts.size()), sources[1].attemptCount);
    ASSERT_TRUE(sources[1].firstAttempt.has_value());
    // Kaydedilen aralıktan seçilen dönem, içe aktarmanın seçtiğiyle aynı.
    const AnalysisPeriod period = chooseAnalysisPeriod(*sources[1].firstAttempt, *sources[1].lastAttempt);
    EXPECT_EQ(real.period.start, period.start);
    EXPECT_EQ(sim.applicationId, sources[2].applicationId);
}

TEST(DataCatalogTest, DeletingAnImportRemovesAllItsDataButNotOthers)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const std::int64_t demoAttempts = count(db, "SELECT COUNT(*) FROM task_attempt");
    const ImportSummary s = importIntoDatabase(db, example(), "silinecek", demo.organizationId);
    ASSERT_GT(count(db, "SELECT COUNT(*) FROM task_attempt"), demoAttempts);

    deleteOrganization(db, s.organizationId);
    EXPECT_EQ(demoAttempts, count(db, "SELECT COUNT(*) FROM task_attempt"));
    EXPECT_EQ(1, count(db, "SELECT COUNT(*) FROM organization"));
    EXPECT_EQ(0, count(db, "SELECT COUNT(*) FROM assumption WHERE organization_id = " + std::to_string(s.organizationId)));
    EXPECT_EQ(0, count(db, "SELECT COUNT(*) FROM usage_event e LEFT JOIN task_attempt t ON t.id = e.task_attempt_id "
                           "WHERE t.id IS NULL"));   // yetim olay kalmadı
    EXPECT_THROW(deleteOrganization(db, demo.organizationId), DatabaseError);   // demo silinemez
    EXPECT_THROW(deleteOrganization(db, 999'999), DatabaseError);
}

TEST(DataCatalogTest, Version4DatabaseIsUpgradedInPlaceWithoutLosingData)
{
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    importIntoDatabase(db, example(), "eski", demo.organizationId);
    // Sürüm 4 dosyasını taklit et: sütun yok, user_version 4.
    db.execute("ALTER TABLE organization DROP COLUMN simulated; PRAGMA user_version = 4;");

    const DemoSummary reopened = openOrCreateDemo(db, APPPULSE_SCHEMA_PATH);
    EXPECT_EQ(demo.organizationId, reopened.organizationId);
    EXPECT_EQ(kSchemaVersion, count(db, "PRAGMA user_version"));
    const std::vector<DataSourceInfo> sources = listDataSources(db);
    ASSERT_EQ(2u, sources.size());   // içe aktarılan veri yerinde
    EXPECT_TRUE(sources[0].simulated);    // demo
    EXPECT_FALSE(sources[1].simulated);   // bilinmiyor -> gerçek
}
