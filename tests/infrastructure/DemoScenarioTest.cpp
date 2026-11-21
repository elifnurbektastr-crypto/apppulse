// Demo senaryosunun uçtan uca testi: SQLite (bellekte) + simülatör + tüm
// repository'ler + AnalyticsService + ImprovementPlanner birlikte.
//
// "Hikâye" testleri, onaylanan senaryonun amacını sabitler (tohum 42):
//   - En pahalı sorun (stok zaman aşımı) şirket genelinde ilk sırada DEĞİL.
//   - Satın alma süreç uyumsuzluğu "önerilmez".
// Not: Rastgele dağılımların sonucu derleyiciye göre değişebilir. Parametreler
// geniş paylarla seçildi (bkz. konsol demosu çıktısı), ama başka bir
// derleyicide bu testler kırılırsa önce senaryo payları gözden geçirilmeli.

#include "infrastructure/DemoScenario.h"

#include "application/AnalyticsService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/DatabaseError.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

namespace {

struct Row {
    std::string title;
    ImprovementRecommendation item;
};

// Konsol demosuyla AYNI kompozisyon: tüm modüllerin planlarını tek listede birleştirir.
std::vector<Row> companyWidePlan(SqliteDatabase& db, const DemoSummary& demo)
{
    const SqliteTaskAttemptRepository attempts(db);
    const SqliteIssueRepository issues(db);
    const SqliteTaskBaselineRepository baselines(db);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db).findByOrganization(demo.organizationId);

    std::vector<Row> rows;
    for (const DemoModule& module : demo.modules) {
        const ModuleLossReport report =
            analytics.analyzeModule(module.id, kDemoAnalysisStart, kDemoAnalysisEnd, assumptions);
        for (const auto& item : planner.plan(report, issues.findByModule(module.id)).items) {
            rows.push_back({item.title, item});
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.item.score > b.item.score; });
    return rows;
}

const Row& findRow(const std::vector<Row>& rows, const std::string& title)
{
    const auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.title == title; });
    if (it == rows.end()) {
        throw std::runtime_error("Satır bulunamadı: " + title);
    }
    return *it;
}

} // namespace

// Bu test sınıfındaki testler aynı (pahalı) kurulumu paylaşır: Veritabanı bir kez
// kurulur. SetUpTestSuite/TearDownTestSuite: GoogleTest'in "bütün testlerden önce/sonra" kancaları.
class DemoScenarioTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        db_ = std::make_unique<SqliteDatabase>(createSchemaDatabase());
        demo_ = std::make_unique<DemoSummary>(seedDemoScenario(*db_));
    }
    static void TearDownTestSuite()
    {
        // reset(): unique_ptr'ın gösterdiği nesneyi şimdi yok et. (Yazmasak da
        // program biterken yok edilirdi; açıkça yazmak sırayı belirginleştirir:
        // önce özet, sonra veritabanı.)
        demo_.reset();
        db_.reset();
    }
    // "static inline" (C++17): Sınıf içinde tanımlanan statik üye; ayrıca .cpp'de
    // tanım satırı gerekmez. unique_ptr: Ham new/delete yerine RAII.
    static inline std::unique_ptr<SqliteDatabase> db_;
    static inline std::unique_ptr<DemoSummary> demo_;
};

TEST_F(DemoScenarioTest, SeedsStructureIssuesAndAttempts)
{
    EXPECT_EQ(3u, demo_->modules.size());
    EXPECT_EQ(4, queryInt(*db_, "SELECT COUNT(*) FROM issue"));
    EXPECT_GT(demo_->attemptCount, 3000u);
    EXPECT_EQ(static_cast<std::int64_t>(demo_->attemptCount), queryInt(*db_, "SELECT COUNT(*) FROM task_attempt"));
    EXPECT_EQ(1, queryInt(*db_, "SELECT COUNT(*) FROM task_baseline WHERE method = 'MANUEL'"));
}

TEST_F(DemoScenarioTest, DataIsClearlyLabeledAsSimulated)
{
    // Bölüm 10: Demo verileri simüle edilmiş olarak AÇIKÇA etiketlenir.
    const auto organization = SqliteStructureRepository(*db_).findOrganization(demo_->organizationId);
    ASSERT_TRUE(organization.has_value());
    EXPECT_NE(organization->name().find("simüle"), std::string::npos);
    EXPECT_EQ("ERP Simülatörü", demo_->sourceName);
    EXPECT_EQ(0, queryInt(*db_, "SELECT COUNT(*) FROM task_attempt WHERE user_code NOT LIKE 'sim-u%'"));
}

TEST_F(DemoScenarioTest, MostExpensiveIssueIsNotTheTopPriority)
{
    const std::vector<Row> rows = companyWidePlan(*db_, *demo_);
    ASSERT_EQ(4u, rows.size());

    const auto mostExpensive = std::max_element(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return a.item.annualizedWeightedLossTl < b.item.annualizedWeightedLossTl;
    });
    EXPECT_EQ("Stok kaydında zaman aşımı", mostExpensive->title);
    EXPECT_NE("Stok kaydında zaman aşımı", rows.front().title);   // ama ilk sırada değil
}

TEST_F(DemoScenarioTest, ProcessMismatchIsNotRecommendedOthersAre)
{
    const std::vector<Row> rows = companyWidePlan(*db_, *demo_);
    EXPECT_FALSE(findRow(rows, "Onay akışı süreçle uyumsuz").item.recommended);
    EXPECT_TRUE(findRow(rows, "Fatura ekranı karmaşık").item.recommended);
    EXPECT_TRUE(findRow(rows, "Sayım ekranı bilinmiyor").item.recommended);
    EXPECT_TRUE(findRow(rows, "Stok kaydında zaman aşımı").item.recommended);
}

TEST_F(DemoScenarioTest, SeedingTheSameDatabaseTwiceIsRejected)
{
    // Kurum adı benzersiz: Demo verisi aynı veritabanına iki kez yazılamaz.
    SqliteDatabase fresh = createSchemaDatabase();
    seedDemoScenario(fresh);
    EXPECT_THROW(seedDemoScenario(fresh), DatabaseError);
}
