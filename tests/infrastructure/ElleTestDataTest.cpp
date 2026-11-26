// data/elle_test.sql: Cevabı ELLE hesaplanmış küçük veri seti (kullanıcının hazırladığı).
//
// Dosya panelde DB Browser ile çalıştırılmak üzere yazıldı; bu test aynı dosyayı otomatik
// çalıştırır ve dosyadaki elle hesabı doğrular:
//   A bölümü: 6 hatasız (10 dk) + 4 hatalı (25 dk) deneme, manuel beklenen süre 10 dk.
//             yıllık kayıp 3.285 TL, net fayda 642,50 TL, geri ödeme ≈ 7,3 ay.
//   B bölümü (dosyada yorum satırı): Etkisiz bir B sorunu aynı 4 hatalı denemede olay üretir.
//             Test bu satırların yorum işaretini kaldırıp çalıştırır.
//
// B testi S2'nin (docs/DOGRULAMA.md) bir sınırını belgeler: A ile B hep birlikte görüldüğü
// için tek başına etkileri ölçülemez; eşit bölme 60 dk'yı 30'ar dk böler ve paylar
// "ayrıştırılamadı" diye işaretlenir (Tampon 13).
// S2 düzeltmesinden SONRA bu test bilerek değiştirilecek (önce/sonra karşılaştırması).

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;

namespace {

constexpr std::int64_t kTestModule = 900;   // dosyadaki modül id'si

std::string elleTestSql()
{
    // Şema dosyasıyla aynı klasörde (data/).
    const std::filesystem::path path = std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "elle_test.sql";
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("data/elle_test.sql okunamadı");
    }
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A bölümü: dosyanın kendisi (B satırları yorum olduğu için çalışmaz).
std::string sectionA()
{
    return elleTestSql();
}

// B bölümü: "-- INSERT INTO issue" ile başlayan ilk yorumlu SQL satırından COMMIT'e kadar
// yorum işaretleri kaldırılır. (Öncesindeki açıklama satırları yorum olarak kalır.)
std::string sectionB()
{
    std::istringstream lines(elleTestSql());
    std::string line;
    std::string sql;
    bool inside = false;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!inside && line.rfind("-- INSERT INTO issue", 0) == 0) {
            inside = true;
        }
        if (inside && line.rfind("COMMIT;", 0) == 0) {
            break;
        }
        if (inside && line.rfind("-- ", 0) == 0) {
            sql += line.substr(3) + "\n";
        }
    }
    if (sql.empty()) {
        throw std::runtime_error("elle_test.sql içinde B bölümü bulunamadı");
    }
    return sql;
}

// Yalnızca "Test" modülünün öncelik satırları.
std::vector<DashboardRow> testModulePlan(SqliteDatabase& db, const DemoSummary& demo)
{
    const SqliteTaskAttemptRepository attempts(db);
    const SqliteIssueRepository issues(db);
    const SqliteStructureRepository structure(db);
    const SqliteTaskBaselineRepository baselines(db);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ScenarioAnalyzer scenarios(analytics);
    const SqliteInterventionRepository interventionRepository(db);
    const ImpactReportService impact(analytics, attempts, issues, interventionRepository);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db).findByOrganization(demo.organizationId);
    return dashboard.build(demo.applicationId, kTestModule, kDemoAnalysisStart, kDemoAnalysisEnd, assumptions)
        .priorities;
}

const DashboardRow& rowTitled(const std::vector<DashboardRow>& rows, const std::string& title)
{
    const auto it = std::find_if(rows.begin(), rows.end(), [&](const DashboardRow& r) { return r.item.title == title; });
    if (it == rows.end()) {
        throw std::runtime_error("satır yok: " + title);
    }
    return *it;
}

} // namespace

TEST(ElleTestDataTest, WorkUnitsRoundTripThroughSqlite)
{
    // Tampon 12a: iş büyüklüğü kaydedilip geri okunur; boş bırakılan boş döner.
    SqliteDatabase db = createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    SqliteTaskAttemptRepository repository(db);
    TaskAttempt sized(demo.modules.front().id, "olcu_isi", "u1", DateTime(2026, 11, 2, 9, 0, 0),
                      DateTime(2026, 11, 2, 9, 20, 0), TaskOutcome::SistemdeTamamlandi);
    sized.setWorkUnits(7);
    TaskAttempt unsized(demo.modules.front().id, "olcu_isi", "u1", DateTime(2026, 11, 3, 9, 0, 0),
                        DateTime(2026, 11, 3, 9, 20, 0), TaskOutcome::SistemdeTamamlandi);
    repository.save(sized);
    repository.save(unsized);
    EXPECT_EQ(7, repository.findById(*sized.id())->workUnits());
    EXPECT_FALSE(repository.findById(*unsized.id())->workUnits().has_value());
}

TEST(ElleTestDataTest, SectionAMatchesTheHandCalculation)
{
    SqliteDatabase db = createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    db.execute(sectionA());

    const std::vector<DashboardRow> rows = testModulePlan(db, demo);
    ASSERT_EQ(1u, rows.size());
    const DashboardRow& a = rows.front();
    EXPECT_EQ("Test sorunu A", a.item.title);
    EXPECT_NEAR(3285.0, a.item.annualizedWeightedLossTl, 1e-6);   // 60 dk × 300 TL/saat × 0,9 × 365 / 30
    EXPECT_NEAR(642.5, a.item.score, 1e-6);                       // 3.285 × 0,5 − 1.000
    EXPECT_TRUE(a.item.recommended);
    ASSERT_EQ(PaybackKind::Months, a.item.payback.kind);
    EXPECT_NEAR(7.3, a.item.payback.months, 0.05);                // 1.000 / (1.642,5 / 12)
}

TEST(ElleTestDataTest, SectionBCannotBeSeparatedBecauseTheIssuesAlwaysCoOccur)
{
    // S2 düzeltmesinden (Tampon 13) SONRA da rakamlar aynı: A ve B bu veride HEP birlikte
    // görülüyor, hiçbirinin tek başına etkisi ölçülemiyor. Hiçbir yöntem bu veriden hangisinin
    // suçlu olduğunu ayıramaz; kural eşit bölmeye düşer (karar 4). Etkisiz B yine "ÖNERİLİR",
    // A "önerilmez" görünür; fark şu ki iki sorunun kaybı artık "ayrıştırılamadı" diye
    // işaretli (13b'de panelde ve öneride uyarı olarak gösterilir).
    SqliteDatabase db = createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    db.execute(sectionA());
    db.execute(sectionB());

    const std::vector<DashboardRow> rows = testModulePlan(db, demo);
    ASSERT_EQ(2u, rows.size());
    const DashboardRow& a = rowTitled(rows, "Test sorunu A");
    const DashboardRow& b = rowTitled(rows, "Test sorunu B (etkisiz)");
    EXPECT_NEAR(1642.5, a.item.annualizedWeightedLossTl, 1e-6);
    EXPECT_NEAR(1642.5, b.item.annualizedWeightedLossTl, 1e-6);   // gerçek kaybı 0 olan soruna
    EXPECT_NEAR(-178.75, a.item.score, 1e-6);
    EXPECT_NEAR(321.25, b.item.score, 1e-6);
    EXPECT_FALSE(a.item.recommended);
    EXPECT_TRUE(b.item.recommended);
    // Tampon 13b: İkisi de "ayrıştırılamadı" uyarısı taşır; kontrol "Belirsiz" der.
    for (const DashboardRow* row : {&a, &b}) {
        EXPECT_TRUE(row->lossUnseparated) << row->item.title;
        EXPECT_EQ(Consistency::Inseparable, row->comparative.consistency) << row->item.title;
        // Tampon 21d: Bu küçük elle test verisinde sorun yalnızca 4 denemede görülüyor: "az veri" de doğru.
        EXPECT_EQ("Az veri (4 gözlem): karar kesin değil; Kayıp ayrıştırılamadı (birlikte görülüyor)",
                  rowWarningText(*row));
    }
}
