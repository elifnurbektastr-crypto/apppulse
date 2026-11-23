// Tampon 18e: Uçtan uca — ajan kaydı -> ortak klasördeki günlükler -> içe aktarma -> panel rakamları.
// Windows'suz: Pencere örnekleri elle verilir (WindowsProbe yerine), gerisi gerçek koddur.
//
// Elle doğrulanabilir senaryo (Kasım 2026'nın 21 iş günü):
//   A (Depo): her gün 3 Mal Kabul işi. 2'si 10 dk, 1'i 20 dk ve içinde "Barkod okunamadı" hata penceresi.
//             Beklenen süre = medyan 10 dk; yavaş iş 20 > 10 × 1,33 -> iş başına 10 dk kayıp.
//             Dönem kaybı = 21 × 10 = 210 dk, tamamı "Barkod okuma hatası"na.
//   B (Satış): her gün 2 Teklif işi, ikisi de 15 dk -> kayıp yok.
//   Yerlerin toplamı = yıllık kayıp kartı; pencere başlıklarındaki gizli bilgiler veritabanına ulaşmaz.

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/ActivityLog.h"
#include "infrastructure/ActivityRecorder.h"
#include "infrastructure/CsvImporter.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <numeric>
#include <string>
#include <vector>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

const std::string kRules = "tur;uygulama;baslik_icerir;modul;is_turu;ad\n"
                           "HATA;erp.exe;Barkod okunamad;;;Barkod okuma hatası\n"
                           "EKRAN;erp.exe;Mal Kabul;Depo;mal_kabul;\n"
                           "EKRAN;erp.exe;Teklif;Satış;teklif_hazirlama;\n";

// Başlıklarda gizli bilgi var (belge no, firma, kişi): hiçbiri günlüğe ya da veritabanına geçmemeli.
const std::string kReceiving = "ERP - Mal Kabul Fişi 4711 - Tedarikçi: Yılmaz Ltd.";
const std::string kOffer = "ERP - Teklif 9932 - Müşteri: Demir A.Ş.";
const std::string kError = "Barkod okunamadı - fiş 4711";
const std::string kMail = "Gelen kutusu - ayse.kaya@firma.com";

class Session {
public:
    explicit Session(const std::string& code) : recorder_(parseActivityRules(kRules), code) {}

    void see(const DateTime& at, const std::string& app, const std::string& title)
    {
        write(recorder_.observe({at, app, title, 0.0}));
    }
    void end(const DateTime& at) { write(recorder_.stop(at)); }
    std::string text() const { return activityLogHeader() + body_; }

private:
    void write(const std::vector<ActivityEvent>& events)
    {
        for (const ActivityEvent& e : events) {
            body_ += formatActivityEvent(e);
        }
    }
    ActivityRecorder recorder_;
    std::string body_;
};

DateTime at(const DateTime& day, int hour, int minute, int second = 0)
{
    return day.plusMinutes(hour * 60.0 + minute + second / 60.0);
}

} // namespace

TEST(AgentEndToEndTest, RecordedLogsReachThePanelAsPlacesWithoutPersonalData)
{
    Session a("AAA111");
    Session b("BBB222");
    int workDays = 0;
    for (int d = 1; d <= 30; ++d) {
        const DateTime day(2026, 11, d);
        const int weekday = (d + 6) % 7;   // 1 Kasım 2026 Pazar: 0 = Pazar ... 6 = Cumartesi
        if (weekday == 0 || weekday == 6) {
            continue;
        }
        ++workDays;
        // A: 09:00–09:10, 09:20–09:30 normal; 09:40–10:00 hatalı (hata penceresi 09:45, 20 sn).
        a.see(at(day, 9, 0), "erp.exe", kReceiving);
        a.see(at(day, 9, 10), "chrome.exe", kMail);
        a.see(at(day, 9, 20), "erp.exe", kReceiving);
        a.see(at(day, 9, 30), "chrome.exe", kMail);
        a.see(at(day, 9, 40), "erp.exe", kReceiving);
        a.see(at(day, 9, 45), "erp.exe", kError);
        a.see(at(day, 9, 45, 20), "erp.exe", kReceiving);
        a.see(at(day, 10, 0), "chrome.exe", kMail);
        a.end(at(day, 17, 0));
        // B: 10:00–10:15 ve 10:30–10:45 Teklif.
        b.see(at(day, 10, 0), "erp.exe", kOffer);
        b.see(at(day, 10, 15), "chrome.exe", kMail);
        b.see(at(day, 10, 30), "erp.exe", kOffer);
        b.see(at(day, 10, 45), "chrome.exe", kMail);
        b.end(at(day, 17, 0));
    }
    ASSERT_EQ(21, workDays);

    // Ortak klasör: her kişinin <kod>.csv'si + ajanın kural dosyası (okuyucu atlamalı).
    const std::filesystem::path folder = std::filesystem::current_path() / "ajan_uctan_uca";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "AAA111.csv", std::ios::binary) << a.text();
    std::ofstream(folder / "BBB222.csv", std::ios::binary) << b.text();
    std::ofstream(folder / "kurallar.csv", std::ios::binary) << kRules;
    for (const std::string& log : {a.text(), b.text()}) {
        for (const char* secret : {"4711", "9932", "Yılmaz", "Demir", "ayse", "chrome", "ERP -"}) {
            EXPECT_EQ(std::string::npos, log.find(secret)) << secret;
        }
    }

    const ImportData data = readActivityFolder(folder);
    std::filesystem::remove_all(folder);
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    EXPECT_EQ(static_cast<std::size_t>(5 * workDays), data.attempts.size());

    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const ImportSummary s = importIntoDatabase(db, data, "uctan_uca", demo.organizationId, "Ajan");
    EXPECT_EQ("Ajan: uctan_uca", s.organizationName);
    EXPECT_EQ(DateTime(2026, 11, 1), s.period.start);
    EXPECT_EQ(DateTime(2026, 12, 1), s.period.end);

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
    const SqliteInterventionRepository interventions(db);
    const ImpactReportService impact(analytics, attempts, issues, interventions);
    const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
    const Assumptions assumptions = *SqliteAssumptionsRepository(db).findByOrganization(s.organizationId);
    const DashboardData d = dashboard.build(s.applicationId, std::nullopt, s.period.start, s.period.end, assumptions);

    // Kayıp yalnızca Depo · mal_kabul'da: 21 × 10 dk; sorun Barkod okuma hatası; sınıflandırılmamış yok.
    EXPECT_NEAR(210.0 / 60.0, d.periodLostHours, 1e-9);
    EXPECT_NEAR(0.0, d.unclassifiedAnnualizedLossTl, 1e-9);
    ASSERT_FALSE(d.lossByPlace.empty());
    const PlaceLoss& top = d.lossByPlace.front();
    EXPECT_EQ("Depo", top.moduleName);
    EXPECT_EQ("mal_kabul", top.taskType);
    EXPECT_EQ(3 * workDays, top.attemptCount);
    EXPECT_NEAR(210.0, top.periodLostMinutes, 1e-9);
    EXPECT_EQ(std::vector<std::string>{"Barkod okuma hatası"}, top.issueTitles);
    ASSERT_TRUE(top.share.has_value());
    EXPECT_NEAR(1.0, *top.share, 1e-9);
    for (const PlaceLoss& place : d.lossByPlace) {
        if (place.moduleName == "Satış") {
            EXPECT_NEAR(0.0, place.annualizedWeightedLossTl, 1e-9);
        }
    }
    const double placesTotal = std::accumulate(d.lossByPlace.begin(), d.lossByPlace.end(), 0.0,
        [](double sum, const PlaceLoss& p) { return sum + p.annualizedWeightedLossTl; });
    EXPECT_NEAR(d.annualizedWeightedLossTl, placesTotal, 1e-6);
    EXPECT_GT(d.annualizedWeightedLossTl, 0.0);
}
