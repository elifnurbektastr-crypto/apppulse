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
#include "application/CsvReport.h"
#include "application/EscapeCheckService.h"
#include "infrastructure/SqliteEscapeCheckRepository.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/DatabaseError.h"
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
#include <memory>
#include <stdexcept>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

namespace {

// Demo planındaki kesin rakamlar MSVC ile üretildi. C++ standardı std::normal_distribution gibi
// dağılımların algoritmasını sabitlemediği için (SimulatorAdapter.h, SINIR) aynı tohum GCC/Clang'da
// biraz farklı veri üretir: rakamlar birkaç yüzde kayar, hikâye (sıralama, sağlamlık, teknik olmayan
// pay) değişmez. Kesin değerler MSVC'de dar, diğer derleyicilerde geniş toleransla denetlenir.
#if defined(_MSC_VER)
constexpr double kPaybackTolerance = 0.05;   // ay
constexpr double kLeakageTolerance = 0.001;  // oran
#else
constexpr double kPaybackTolerance = 0.10;   // göreli (%10)
constexpr double kLeakageTolerance = 0.005;  // oran
#endif

double paybackTolerance(double plannedMonths)
{
#if defined(_MSC_VER)
    (void)plannedMonths;
    return kPaybackTolerance;
#else
    return kPaybackTolerance * plannedMonths;
#endif
}

// Panel ve konsol demosuyla AYNI kompozisyon: şirket geneli öncelik listesi DashboardService'ten.
DashboardData companyDashboard(SqliteDatabase& db, const DemoSummary& demo)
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

    return dashboard.build(demo.applicationId, std::nullopt, kDemoAnalysisStart, kDemoAnalysisEnd, assumptions);
}

std::vector<DashboardRow> companyWidePlan(SqliteDatabase& db, const DemoSummary& demo)
{
    return companyDashboard(db, demo).priorities;   // değerle dönen vektör TAŞINIR (sarkan referans yok)
}

const DashboardRow& findRow(const std::vector<DashboardRow>& rows, const std::string& title)
{
    const auto it = std::find_if(rows.begin(), rows.end(),
                                 [&](const DashboardRow& r) { return r.item.title == title; });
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
    EXPECT_EQ(4u, demo_->modules.size());                        // + Sevkiyat (önce/sonra demosu)
    EXPECT_EQ(5, queryInt(*db_, "SELECT COUNT(*) FROM issue"));  // + Barkod okuyucu hatası (çözüldü)
    EXPECT_EQ(1, queryInt(*db_, "SELECT COUNT(*) FROM intervention"));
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
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    ASSERT_EQ(4u, rows.size());

    const auto mostExpensive = std::max_element(rows.begin(), rows.end(),
        [](const DashboardRow& a, const DashboardRow& b) {
            return a.item.annualizedWeightedLossTl < b.item.annualizedWeightedLossTl;
        });
    EXPECT_EQ("Stok kaydında zaman aşımı", mostExpensive->item.title);
    EXPECT_NE("Stok kaydında zaman aşımı", rows.front().item.title);   // ama ilk sırada değil
}

TEST_F(DemoScenarioTest, ProcessMismatchIsNotRecommendedOthersAre)
{
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    EXPECT_FALSE(findRow(rows, "Onay akışı süreçle uyumsuz").item.recommended);
    EXPECT_TRUE(findRow(rows, "Fatura ekranı karmaşık").item.recommended);
    EXPECT_TRUE(findRow(rows, "Sayım ekranı bilinmiyor").item.recommended);
    EXPECT_TRUE(findRow(rows, "Stok kaydında zaman aşımı").item.recommended);
}

TEST_F(DemoScenarioTest, EachIssueGetsTheActionOfItsRootCause)
{
    // İş birimi 2: Demo senaryosunda dört kök neden, dört farklı öneri.
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    EXPECT_EQ("Hatayı düzelt", findRow(rows, "Stok kaydında zaman aşımı").item.action.title);
    EXPECT_EQ("Eğitim ver", findRow(rows, "Sayım ekranı bilinmiyor").item.action.title);
    EXPECT_EQ("Arayüzü iyileştir", findRow(rows, "Fatura ekranı karmaşık").item.action.title);
    EXPECT_EQ("Süreci gözden geçir", findRow(rows, "Onay akışı süreçle uyumsuz").item.action.title);
}

TEST_F(DemoScenarioTest, MostExpensiveFixIsAlsoTheRiskiestInvestment)
{
    // İş birimi 3'ün demo mesajı: En pahalı sorunun (pahalı) çözümü kötümser
    // senaryoda kendini amorti etmiyor; ucuz çözümler her senaryoda kârlı.
    // (Konsol demosunda tohum 42 ile paylar: Fatura kötümser +12.464 TL, Sayım +12.125 TL,
    //  Zaman aşımı kötümser −9.206 TL, Onay akışı iyimser −6.826 TL.)
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    EXPECT_EQ(Robustness::Robust, findRow(rows, "Fatura ekranı karmaşık").robustness);
    EXPECT_EQ(Robustness::Robust, findRow(rows, "Sayım ekranı bilinmiyor").robustness);
    EXPECT_EQ(Robustness::AssumptionDependent, findRow(rows, "Stok kaydında zaman aşımı").robustness);
    EXPECT_EQ(Robustness::NotProfitable, findRow(rows, "Onay akışı süreçle uyumsuz").robustness);
}

TEST_F(DemoScenarioTest, PaybackMonthsMatchThePlan)
{
    // İş birimi 4 planındaki elle hesaplanmış değerler (tohum 42):
    //   Sayım 3.000 / (23.877 / 12) ≈ 1,5   Fatura 5.000 / (33.106 / 12) ≈ 1,8
    //   Zaman aşımı 40.000 / (52.666 / 12) ≈ 9,1   Onay akışı 15.000 / (5.228 / 12) ≈ 34,4
    // Tampon 14 (hacme göre yıllıklandırma): Ekim biraz daha sakin olduğu için yıllık kayıplar
    // %0,7 artar -> zaman aşımı 9,05, onay akışı 34,19 ay.
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    EXPECT_NEAR(1.51, findRow(rows, "Sayım ekranı bilinmiyor").item.payback.months, paybackTolerance(1.51));
    EXPECT_NEAR(1.81, findRow(rows, "Fatura ekranı karmaşık").item.payback.months, paybackTolerance(1.81));
    EXPECT_NEAR(9.05, findRow(rows, "Stok kaydında zaman aşımı").item.payback.months, paybackTolerance(9.05));
    EXPECT_NEAR(34.19, findRow(rows, "Onay akışı süreçle uyumsuz").item.payback.months, paybackTolerance(34.19));

    // "Kârlı değil" (ilk yıl) ama "geri ödenmez" değil: yaklaşık 3 yılda geri öder.
    EXPECT_EQ(PaybackKind::Months, findRow(rows, "Onay akışı süreçle uyumsuz").item.payback.kind);
}

TEST_F(DemoScenarioTest, MostOfTheClassifiedLossIsNotTechnical)
{
    // Demonun İş birimi 2 mesajı: Kaybın çoğu yazılım ekibinin değil; arayüz,
    // eğitim ve süreç tarafının işi.
    const SqliteTaskAttemptRepository attempts(*db_);
    const SqliteIssueRepository issues(*db_);
    const SqliteStructureRepository structure(*db_);
    const SqliteTaskBaselineRepository baselines(*db_);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const NetBenefitStrategy strategy;
    const ImprovementPlanner planner(strategy);
    const ScenarioAnalyzer scenarios(analytics);
    const SqliteInterventionRepository interventionRepository(*db_);
    const ImpactReportService impact(analytics, attempts, issues, interventionRepository);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(*db_).findByOrganization(demo_->organizationId);

    const DashboardData data =
        dashboard.build(demo_->applicationId, std::nullopt, kDemoAnalysisStart, kDemoAnalysisEnd, assumptions);
    ASSERT_TRUE(data.nonTechnicalShare.has_value());
    EXPECT_GT(*data.nonTechnicalShare, 0.5);

    // İş birimi 5 (aynı kurulumu kullanmak için burada): ERP yatırımı 2.500.000 TL.
    // Tampon'da Sevkiyat modülü eklendi (334.218 TL), Tampon 8'de teslimat kaçışları
    // (+≈ 4.106 TL, sınıflandırılmamış): 338.324 / 2.500.000 ≈ %13,5; aralık ≈ %11,9 – %15,2.
    // (Dört hikâye sorununun rakamları değişmedi; yalnızca toplama yeni kayıplar eklendi.)
    // Tampon 14 (hacme göre yıllıklandırma): 339.338 TL, %13,57 (sınır içinde).
    ASSERT_TRUE(data.leakage.has_value());
    EXPECT_NEAR(0.1353, data.leakage->expected, kLeakageTolerance);
    EXPECT_NEAR(0.1189, data.leakage->pessimistic, kLeakageTolerance);
    EXPECT_NEAR(0.1518, data.leakage->optimistic, kLeakageTolerance);

    // Sorunlar sekmesi: dört açık sorunun hepsi, yıllık kayba göre. En pahalısı (zaman aşımı)
    // öncelik listesinde 3. sırada: "en pahalı ≠ en öncelikli".
    ASSERT_EQ(4u, data.issuesByLoss.size());
    EXPECT_EQ("Stok kaydında zaman aşımı", data.issuesByLoss.front().item.title);
    EXPECT_EQ("Onay akışı süreçle uyumsuz", data.issuesByLoss.back().item.title);
    EXPECT_EQ("Stok kaydında zaman aşımı", data.priorities[2].item.title);

    // Tampon: önce/sonra. Barkod hatası 9 Kasım'da düzeltildi; tahminin ~%71'i gerçekleşti.
    // (Tampon 14'ten önce %63: Eski kural gün başınaydı; "sonra" daha yoğun olduğu için kayıp
    // olduğundan büyük görünüyordu. Artık iki pencere de aynı yıllık hacimle çevriliyor.)
    ASSERT_EQ(1u, data.interventions.size());
    const InterventionImpact& barcode = data.interventions.front();
    EXPECT_EQ("Barkod okuyucu hatası", barcode.issueTitle);
    EXPECT_TRUE(barcode.sufficientData);
    EXPECT_DOUBLE_EQ(30.0, barcode.beforeDays);
    EXPECT_DOUBLE_EQ(22.0, barcode.afterDays);   // veri 1 Aralık'ta bitiyor
    EXPECT_LT(barcode.afterAnnualLossTl, barcode.beforeAnnualLossTl);
    ASSERT_TRUE(barcode.realizationRate.has_value());
    EXPECT_NEAR(0.71, *barcode.realizationRate, 0.02);
    EXPECT_LT(*barcode.realizationRate, 1.0);    // "tahmini tasarruf ≠ gerçekleşen tasarruf"

    // Grafik serisi: 5 Ekim - 23 Kasım arası 8 tam hafta; 9 Kasım'dan sonraki 3 haftanın
    // ortalama kaybı önceki 5 haftanınkinden düşük.
    ASSERT_EQ(8u, barcode.weekly.size());
    double before = 0.0;
    double after = 0.0;
    for (const WeeklyLoss& week : barcode.weekly) {
        (week.weekStart < kDemoInterventionDate ? before : after) += week.weightedLossTl;
    }
    EXPECT_LT(after / 3.0, before / 5.0);

    // Tampon 7a, uçtan uca: Demo verisinin CSV raporu. Bilgi bloğu simüle veri etiketini
    // taşır; tablo öncelik sırasıyla dört satırdır ve ilk satır en öncelikli sorundur.
    CsvReportContext context;
    context.organizationName = demo_->organizationName;
    context.applicationName = demo_->applicationName;
    context.sourceName = demo_->sourceName;
    context.simulated = true;
    context.periodStart = kDemoAnalysisStart;
    context.periodEnd = kDemoAnalysisEnd;
    context.moduleFilter = "Tüm modüller";
    context.sortOrder = "Net fayda (ilk yıl)";
    context.assumptions = assumptions;
    const std::string csv = buildPriorityCsv(data, context);
    EXPECT_NE(std::string::npos, csv.find("Veri;SİMÜLE VERİ"));
    EXPECT_NE(std::string::npos, csv.find("Kurum;Demo Lojistik A.Ş. (simüle veri)\r\n"));
    EXPECT_NE(std::string::npos, csv.find("\r\n1;Önerilir;Fatura;Fatura ekranı karmaşık;"));
    EXPECT_NE(std::string::npos, csv.find("\r\n4;Önerilmez;Satın Alma;Onay akışı süreçle uyumsuz;"));
    EXPECT_EQ(std::string::npos, csv.find("\r\n5;"));   // çözülmüş barkod sorunu yok
}

TEST_F(DemoScenarioTest, SolvedIssueIsNotInThePriorityList)
{
    // Çözülmüş (COZULDU) barkod sorunu öncelik listesine girmez; hikâyenin dört sorunu aynen kalır.
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    EXPECT_EQ(4u, rows.size());
    EXPECT_EQ(rows.end(), std::find_if(rows.begin(), rows.end(), [](const DashboardRow& r) {
        return r.item.title == "Barkod okuyucu hatası";
    }));
}

TEST_F(DemoScenarioTest, OpenOrCreateSeedsOnceThenReusesExistingData)
{
    // Panel açılışı: Boş veritabanında kurar, ikinci açılışta mevcut veriyi bulur.
    SqliteDatabase fresh(":memory:");   // şema bile yok
    const DemoSummary first = openOrCreateDemo(fresh, APPPULSE_SCHEMA_PATH);
    const DemoSummary second = openOrCreateDemo(fresh, APPPULSE_SCHEMA_PATH);

    EXPECT_EQ(first.organizationId, second.organizationId);
    EXPECT_EQ(first.applicationId, second.applicationId);
    EXPECT_EQ(first.attemptCount, second.attemptCount);
    EXPECT_EQ(4u, second.modules.size());
    EXPECT_EQ(kDemoOrganizationName, second.organizationName);
    EXPECT_EQ(1, queryInt(fresh, "SELECT COUNT(*) FROM organization"));   // iki kez kurulmadı
}

TEST_F(DemoScenarioTest, ComparativeCheckAgreesWithTheAssignment)
{
    // Tampon 9 (Bölüm 7.3): Dört hikâye sorununda atanan ölçülmüş kayıp ile hatalı/hatasız
    // medyan farkından gelen tahmin birbirine yakın (oran ≈ 0,98 – 1,09). Not: Simüle veri
    // atama kuralının varsaydığı mekanizmayla üretildiği için bu, kodun doğru çalıştığını
    // gösterir; kuralın gerçek dünyada geçerli olduğunu değil.
    const std::vector<DashboardRow> rows = companyWidePlan(*db_, *demo_);
    ASSERT_EQ(4u, rows.size());
    for (const DashboardRow& row : rows) {
        EXPECT_EQ(Consistency::Consistent, row.comparative.consistency) << row.item.title;
        ASSERT_TRUE(row.comparative.ratio.has_value()) << row.item.title;
        EXPECT_GT(*row.comparative.ratio, 0.9) << row.item.title;
        EXPECT_LT(*row.comparative.ratio, 1.2) << row.item.title;
        ASSERT_EQ(1u, row.comparative.parts.size());   // her sorun tek iş türünde
    }
    const DashboardRow& timeout = findRow(rows, "Stok kaydında zaman aşımı");
    EXPECT_NEAR(12.1, *timeout.comparative.parts[0].cleanMedian, 0.1);
    EXPECT_NEAR(28.0, *timeout.comparative.parts[0].errorMedian, 0.1);
}

TEST_F(DemoScenarioTest, EscapeChecksTellTheConfirmationStory)
{
    // Tampon 8 demo: Ana modüllerdeki şüpheler geçmişte "hayır" denmiş (beklemede yok);
    // Sevkiyat/teslimat_kaydi'nda 3 "evet", 2 "hayır", son günlerden 3 bekleyen.
    SqliteTaskAttemptRepository attempts(*db_);
    SqliteEscapeCheckRepository checks(*db_);
    SqliteTaskBaselineRepository baselines(*db_);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const EscapeCheckService service(attempts, baseline, checks);
    const Assumptions assumptions = *SqliteAssumptionsRepository(*db_).findByOrganization(demo_->organizationId);

    for (const DemoModule& module : demo_->modules) {
        const auto pending = service.pending(module.id, assumptions);
        if (module.name != "Sevkiyat") {
            EXPECT_TRUE(pending.empty()) << module.name;
            continue;
        }
        ASSERT_EQ(3u, pending.size());
        for (const SuspectedEscape& suspicion : pending) {
            EXPECT_EQ("teslimat_kaydi", suspicion.taskType);
            EXPECT_EQ(SuspicionReason::Abandoned, suspicion.reason);
            EXPECT_DOUBLE_EQ(25.0, suspicion.estimatedMinutes);   // teyitli 20 / 25 / 30'un medyanı
            EXPECT_FALSE(suspicion.issueId.has_value());          // sınıflandırılmamış
            EXPECT_LT(DateTime(2026, 11, 24), suspicion.startedAt);
        }
    }
    EXPECT_EQ(3, queryInt(*db_, "SELECT COUNT(*) FROM escape_check WHERE answer = 'EVET'"));
    EXPECT_GT(queryInt(*db_, "SELECT COUNT(*) FROM escape_check WHERE answer = 'HAYIR'"), 2);   // + ana modüller
    // Şüpheli olayların tamamı bekleyenlerdir (cevaplananlar dönüştü ya da silindi).
    EXPECT_EQ(3, queryInt(*db_, "SELECT COUNT(*) FROM usage_event WHERE data_source = 'SUPHELI_KACIS'"));
}

TEST_F(DemoScenarioTest, SchemaFileVersionMatchesTheCode)
{
    // schema.sql sonundaki "PRAGMA user_version" ile kSchemaVersion aynı olmalı;
    // biri değişip diğeri unutulursa panel her açılışta "şema eski" derdi.
    EXPECT_EQ(kSchemaVersion, queryInt(*db_, "PRAGMA user_version"));
}

TEST_F(DemoScenarioTest, OutdatedDatabaseIsRejectedWithAClearMessage)
{
    // Tampon 8 öncesi bir dosyayı taklit et: şema var ama sürüm eski.
    SqliteDatabase old = createSchemaDatabase();
    old.execute("PRAGMA user_version = 1;");
    try {
        openOrCreateDemo(old, APPPULSE_SCHEMA_PATH);
        FAIL() << "eski şema kabul edilmemeliydi";
    } catch (const DatabaseError& e) {
        EXPECT_NE(std::string::npos, std::string(e.what()).find("şeması eski"));
    }
}

TEST_F(DemoScenarioTest, RecreateReplacesTheData)
{
    SqliteDatabase fresh = createSchemaDatabase();
    const DemoSummary original = seedDemoScenario(fresh, 42);
    const DemoSummary other = recreateDemo(fresh, 7);   // farklı tohum

    EXPECT_EQ(1, queryInt(fresh, "SELECT COUNT(*) FROM organization"));
    EXPECT_EQ(static_cast<std::int64_t>(other.attemptCount), queryInt(fresh, "SELECT COUNT(*) FROM task_attempt"));
    EXPECT_EQ(original.attemptCount, other.attemptCount);   // miktar profillerden gelir, aynı
}

TEST_F(DemoScenarioTest, SeedingTheSameDatabaseTwiceIsRejected)
{
    // Kurum adı benzersiz: Demo verisi aynı veritabanına iki kez yazılamaz.
    SqliteDatabase fresh = createSchemaDatabase();
    seedDemoScenario(fresh);
    EXPECT_THROW(seedDemoScenario(fresh), DatabaseError);
}

// Tampon 18a: Paket kullanıcının klasörüne açılır (ör. "C:\Users\Öğrenci Çalışan\İndirilenler").
// Şema dosyası Türkçe karakterli bir yoldan da okunabilmeli (yol UTF-8 verilir).
TEST(DemoScenarioPathTest, SchemaIsReadFromAFolderWithTurkishCharacters)
{
    const std::filesystem::path folder = std::filesystem::current_path() / std::filesystem::u8path("şema_İĞÜ_test");
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::filesystem::copy_file(std::filesystem::u8path(APPPULSE_SCHEMA_PATH), folder / "schema.sql");

    SqliteDatabase db(":memory:");
    const std::string schemaPath = (folder / "schema.sql").u8string();   // UTF-8, panelin verdiği gibi
    const DemoSummary demo = openOrCreateDemo(db, schemaPath);
    EXPECT_GT(demo.attemptCount, 0u);
    std::filesystem::remove_all(folder);
}

// Tampon 20a: Ekranlar arası tutarlılık. Genel bakıştaki halka (kök nedenler + belirsiz + çözülmüş) ve
// yerler, yıllık kayıp kartının parçalarıdır: toplamları kartla AYNI olmalı.
TEST_F(DemoScenarioTest, LossPartsAddUpToTheAnnualTotal)
{
    const DashboardData d = companyDashboard(*db_, *demo_);
    double causes = 0.0;
    for (const RootCauseLoss& c : d.lossByRootCause) {
        causes += c.annualizedWeightedLossTl;
    }
    // Demoda barkod sorunu 9 Kasım'da çözüldü: dönemin başındaki kaybı "çözülmüş" kısımda.
    EXPECT_GT(d.resolvedAnnualizedLossTl, 0.0);
    EXPECT_NEAR(d.annualizedWeightedLossTl, causes + d.unclassifiedAnnualizedLossTl + d.resolvedAnnualizedLossTl, 1e-6);
    double places = 0.0;
    for (const PlaceLoss& p : d.lossByPlace) {
        places += p.annualizedWeightedLossTl;
    }
    EXPECT_NEAR(d.annualizedWeightedLossTl, places, 1e-6);
}

// Tampon 20a: "Nasıl hesaplandı?" dökümünün her adımı bir öncekinden çıkar ve sonuç karttaki rakamdır.
TEST_F(DemoScenarioTest, AnnualLossBreakdownReproducesTheCard)
{
    const DashboardData d = companyDashboard(*db_, *demo_);
    const Assumptions assumptions = *SqliteAssumptionsRepository(*db_).findByOrganization(demo_->organizationId);
    const LossBreakdown b = explainAnnualLoss(d, assumptions);
    EXPECT_NEAR(b.lostMinutes / 60.0 * b.hourlyCostTl, b.rawTl, 1e-6);
    ASSERT_TRUE(b.weightRatio.has_value());
    ASSERT_TRUE(b.annualFactor.has_value());
    EXPECT_NEAR(b.rawTl * *b.weightRatio, b.weightedTl, 1e-6);
    EXPECT_NEAR(b.weightedTl * *b.annualFactor, d.annualizedWeightedLossTl, 1e-6);
    EXPECT_GT(*b.weightRatio, 0.0);
    EXPECT_LE(*b.weightRatio, 1.0);
}
