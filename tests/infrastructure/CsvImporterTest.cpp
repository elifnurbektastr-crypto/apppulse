// Tampon 17b: Okunan CSV verisini yeni bir kurum olarak veritabanına yazma.

#include "infrastructure/CsvImporter.h"

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <sstream>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

namespace {

// Plandaki örnek (CsvImportTest ile aynı).
const std::string kAttempts =
    "modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;is_buyuklugu;sorunlar;hata_tekrari;kacis_araci;kacis_dk\n"
    "Stok;stok_guncelleme;K017;03.11.2026 09:15;03.11.2026 09:41;SISTEMDE;7;Kayıt zaman aşımı;3;;\n"
    "Stok;stok_guncelleme;K004;03.11.2026 10:02;03.11.2026 10:14;SISTEMDE;;;;;\n"
    "Fatura;fatura_kesme;K011;03.11.2026 11:20;03.11.2026 11:58;BASKA_YOLDA;;Fatura ekranı karmaşık;1;Excel;20\n";
const std::string kIssues =
    "modul;sorun;kok_neden;cozum_maliyeti;giderilebilir_oran\n"
    "Stok;Kayıt zaman aşımı;TEKNIK_HATA;40.000;0,6\n";

class CsvImporterTest : public ::testing::Test {
protected:
    CsvImporterTest()
        : db_(createSchemaDatabase())
        , demo_(seedDemoScenario(db_))   // varsayımları kopyalanacak bir kurum (ve dokunulmaması gereken demo)
    {
    }

    ImportSummary importExample(const std::string& source = "ornek")
    {
        const ImportData data = parseImport(kAttempts, std::string_view(kIssues));
        return importIntoDatabase(db_, data, source, demo_.organizationId);
    }

    std::int64_t count(const std::string& table) { return queryInt(db_, "SELECT COUNT(*) FROM " + table); }

    SqliteDatabase db_;
    DemoSummary demo_;
};

const Issue& issueTitled(const std::vector<Issue>& issues, const std::string& title)
{
    const auto it = std::find_if(issues.begin(), issues.end(), [&](const Issue& i) { return i.title() == title; });
    if (it == issues.end()) {
        throw std::runtime_error("sorun yok: " + title);
    }
    return *it;
}

} // namespace

TEST_F(CsvImporterTest, ExampleBecomesANewOrganization)
{
    const std::int64_t demoAttempts = count("task_attempt");
    const ImportSummary s = importExample();

    EXPECT_EQ("CSV: ornek", s.organizationName);
    EXPECT_EQ(kImportedApplicationName, s.applicationName);
    EXPECT_EQ(2u, s.moduleCount);
    EXPECT_EQ(2u, s.issueCount);
    EXPECT_EQ(1u, s.defaultedIssueCount);   // "Fatura ekranı karmaşık" listede yok
    EXPECT_EQ(3u, s.attemptCount);
    EXPECT_EQ(demoAttempts + 3, count("task_attempt"));   // demo yerinde, üstüne 3

    // Varsayımlar kopyalandı, yatırım boş (karar 3).
    SqliteAssumptionsRepository assumptions(db_);
    EXPECT_DOUBLE_EQ(assumptions.findByOrganization(demo_.organizationId)->hourlyCost(),
                     assumptions.findByOrganization(s.organizationId)->hourlyCost());
    const SqliteStructureRepository structure(db_);
    EXPECT_FALSE(structure.findApplication(s.applicationId)->investmentCost().has_value());

    // Sorunlar: listeden gelen bilgileriyle, eksik olan varsayılanlarla (karar 2).
    const std::vector<Module> modules = structure.findModulesByApplication(s.applicationId);
    ASSERT_EQ(2u, modules.size());
    EXPECT_EQ("Stok", modules[0].name());   // denemelerde görülme sırası
    const SqliteIssueRepository issueRepository(db_);
    // Listeler değişkende tutulur: issueTitled listedeki elemana referans döndürür (geçici liste olmaz).
    const std::vector<Issue> stockIssues = issueRepository.findByModule(*modules[0].id());
    const std::vector<Issue> invoiceIssues = issueRepository.findByModule(*modules[1].id());
    const Issue& timeout = issueTitled(stockIssues, "Kayıt zaman aşımı");
    EXPECT_DOUBLE_EQ(40000.0, timeout.solutionCost());
    EXPECT_DOUBLE_EQ(0.6, timeout.remediableRatio());
    const Issue& screen = issueTitled(invoiceIssues, "Fatura ekranı karmaşık");
    EXPECT_EQ(RootCause::TeknikHata, screen.rootCause());
    EXPECT_DOUBLE_EQ(0.0, screen.solutionCost());
    EXPECT_DOUBLE_EQ(0.5, screen.remediableRatio());
}

TEST_F(CsvImporterTest, EventsAreAttachedToTheirIssues)
{
    const ImportSummary s = importExample();
    const SqliteStructureRepository structure(db_);
    const std::vector<Module> modules = structure.findModulesByApplication(s.applicationId);
    const SqliteTaskAttemptRepository attempts(db_);

    const std::vector<TaskAttempt> stock = attempts.findByModule(*modules[0].id());
    ASSERT_EQ(2u, stock.size());
    EXPECT_EQ(7, stock[0].workUnits());
    ASSERT_EQ(1u, stock[0].events().size());   // hata, tekrar 3, soruna bağlı
    const UsageEvent& friction = *stock[0].events()[0];
    EXPECT_EQ(EventType::Friction, friction.type());
    EXPECT_TRUE(friction.issueId().has_value());
    EXPECT_DOUBLE_EQ(15.0, friction.estimatedLostMinutes(Assumptions(300.0)));   // 3 tekrar × 5 dk
    EXPECT_TRUE(stock[1].events().empty());     // temiz deneme

    const std::vector<TaskAttempt> invoice = attempts.findByModule(*modules[1].id());
    ASSERT_EQ(1u, invoice.size());
    ASSERT_EQ(2u, invoice[0].events().size());   // hata + kaçış, ikisi de aynı soruna
    EXPECT_EQ(EventType::Workaround, invoice[0].events()[1]->type());
    EXPECT_EQ(DataSource::CalisanBildirimi, invoice[0].events()[1]->source());
    EXPECT_EQ(invoice[0].events()[0]->issueId(), invoice[0].events()[1]->issueId());
}

TEST_F(CsvImporterTest, SameFolderTwiceGetsANumberedName)
{
    importExample();
    EXPECT_EQ("CSV: ornek (2)", importExample().organizationName);
}

TEST_F(CsvImporterTest, InvalidDataWritesNothing)
{
    const std::int64_t organizations = count("organization");
    const ImportData bad = parseImport("modul;is_turu\n", std::nullopt);
    EXPECT_THROW(importIntoDatabase(db_, bad, "kotu", demo_.organizationId), DomainError);
    EXPECT_EQ(organizations, count("organization"));
}

TEST_F(CsvImporterTest, FailureHalfwayRollsEverythingBack)
{
    // Karar 5 (ya hepsi ya hiçbiri): Son deneme domain kuralına takılırsa (boş kullanıcı kodu)
    // kurum, modüller, sorunlar ve önceki denemeler de geri alınır.
    ImportData data = parseImport(kAttempts, std::string_view(kIssues));
    ASSERT_TRUE(data.ok());
    data.attempts.back().userCode.clear();   // denetimi atlatılmış bozuk veri (savunma)
    const std::int64_t organizations = count("organization");
    const std::int64_t attempts = count("task_attempt");
    const std::int64_t issues = count("issue");

    EXPECT_THROW(importIntoDatabase(db_, data, "yarim", demo_.organizationId), DomainError);
    EXPECT_EQ(organizations, count("organization"));
    EXPECT_EQ(attempts, count("task_attempt"));
    EXPECT_EQ(issues, count("issue"));
    // Veritabanı kullanılabilir kalır: aynı veri düzeltilince yüklenir.
    EXPECT_EQ("CSV: ornek", importExample().organizationName);
}

TEST_F(CsvImporterTest, ImportedDataFlowsThroughTheWholeCalculation)
{
    // Uçtan uca: Ekim + Kasım iş günleri, günde 4 deneme (3 temiz 10 dk, 1 hatalı 25 dk).
    // Dönem otomatik Kasım olmalı; sorun öncelik listesine kayıpla girmeli.
    std::ostringstream csv;
    csv << "modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;sorunlar;hata_tekrari\n";
    for (DateTime day(2026, 10, 1); day < DateTime(2026, 12, 1); day = day.plusMinutes(24 * 60)) {
        if (day.isoWeekday() >= 6) {
            continue;
        }
        const std::string date = day.toString().substr(0, 10);
        for (int i = 0; i < 4; ++i) {
            const bool error = i == 3;
            const std::string start = date + "T" + std::to_string(10 + i) + ":00";
            const std::string end = date + "T" + std::to_string(10 + i) + (error ? ":25" : ":10");
            csv << "Stok;stok_guncelleme;K" << i << ";" << start << ";" << end << ";SISTEMDE;"
                << (error ? "Kayıt zaman aşımı;2" : ";") << "\n";
        }
    }
    const ImportData data = parseImport(csv.str(), std::string_view(kIssues));
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    const ImportSummary s = importIntoDatabase(db_, data, "uctan_uca", demo_.organizationId);
    EXPECT_EQ(DateTime(2026, 11, 1), s.period.start);
    EXPECT_EQ(DateTime(2026, 12, 1), s.period.end);
    EXPECT_TRUE(s.period.fullMonth);

    const SqliteTaskAttemptRepository attempts(db_);
    const SqliteIssueRepository issues(db_);
    const SqliteStructureRepository structure(db_);
    const SqliteTaskBaselineRepository baselines(db_);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ScenarioAnalyzer scenarios(analytics);
    const SqliteInterventionRepository interventions(db_);
    const ImpactReportService impact(analytics, attempts, issues, interventions);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db_).findByOrganization(s.organizationId);
    const DashboardData view =
        dashboard.build(s.applicationId, std::nullopt, s.period.start, s.period.end, assumptions);

    ASSERT_EQ(1u, view.priorities.size());
    EXPECT_EQ("Kayıt zaman aşımı", view.priorities[0].item.title);
    EXPECT_GT(view.priorities[0].item.annualizedWeightedLossTl, 0.0);
    // Kasım'da 21 iş günü × 1 hatalı deneme × 15 dk = 315 dk (beklenen süre: temizlerin medyanı 10 dk).
    EXPECT_NEAR(315.0 / 60.0, view.periodLostHours, 1e-9);
}

TEST_F(CsvImporterTest, CommittedExampleFolderImports)
{
    // data/import/ornek (depoda, docs/ICE_AKTARMA.md): Örnek bozulursa bu test kırılır.
    // 14 Eylül – 20 Kasım 2026 iş günleri -> son tam ay Ekim. "Yazdırma hatası" sorunlar.csv'de
    // bilerek yok (varsayılanla oluşturulur).
    const std::filesystem::path folder =
        std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "import" / "ornek";
    const ImportData data = readImportFolder(folder);
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    const ImportSummary s = importIntoDatabase(db_, data, "ornek", demo_.organizationId);
    EXPECT_EQ(900u, s.attemptCount);
    EXPECT_EQ(2u, s.moduleCount);
    EXPECT_EQ(4u, s.issueCount);
    EXPECT_EQ(1u, s.defaultedIssueCount);
    EXPECT_EQ(DateTime(2026, 10, 1), s.period.start);
    EXPECT_EQ(DateTime(2026, 11, 1), s.period.end);
    EXPECT_TRUE(s.period.fullMonth);
}
