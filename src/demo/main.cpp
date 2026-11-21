// -----------------------------------------------------------------------------
// apppulse_demo - uçtan uca konsol demosu
// -----------------------------------------------------------------------------
// Akış (panelin de izleyeceği akış):
//   1. Şemayı yükle, demo verisini kur (simülatör + repository'ler)
//   2. Varsayımları depodan oku
//   3. Her modül için AnalyticsService -> ModuleLossReport
//   4. Her modül için ImprovementPlanner -> öncelik listesi
//   5. Tüm modüllerin önerilerini tek listede birleştir ("şirket geneli öncelik")
//
// "Kompozisyon kökü" (composition root): Somut sınıfların (Sqlite..., Median...,
// TimeBased...) oluşturulup birbirine bağlandığı TEK yer burası. Servisler
// yalnızca arayüzleri görür; hangi somut sınıfın kullanılacağına burada karar verilir.

#include "application/AnalyticsService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX              // windows.h'nin min/max makroları std::min/max ile çakışmasın
#define WIN32_LEAN_AND_MEAN   // windows.h'nin yalnızca gerekli kısmı
#include <windows.h>
#endif

using namespace apppulse;
using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

// Türkçe sayı biçimi: 1916.25 -> "1.916,25"
std::string formatNumber(double value, int decimals = 2)
{
    std::ostringstream raw;
    raw << std::fixed << std::setprecision(decimals) << std::fabs(value);
    const std::string text = raw.str();
    const std::size_t dot = text.find('.');
    const std::string integerPart = text.substr(0, dot);

    std::string grouped;
    for (std::size_t i = 0; i < integerPart.size(); ++i) {
        if (i > 0 && (integerPart.size() - i) % 3 == 0) {
            grouped += '.';
        }
        grouped += integerPart[i];
    }
    std::string result = (value < 0 && std::fabs(value) >= 0.005 ? "-" : "") + grouped;
    if (dot != std::string::npos) {
        result += ',' + text.substr(dot + 1);
    }
    return result;
}

std::string tl(double value) { return formatNumber(value) + " TL"; }

std::string readTextFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Şema dosyası okunamadı: " + path);
    }
    std::ostringstream content;
    content << in.rdbuf();
    return content.str();
}

// Şirket geneli listede satırın hangi modülden geldiğini de göstermek için.
struct RankedRow {
    std::string moduleName;
    ImprovementRecommendation item;
};

void printModuleReport(const std::string& moduleName, const ModuleLossReport& report,
                       const ImprovementPlan& plan)
{
    std::cout << "\n=== Modül: " << moduleName << " ===\n";
    std::cout << "Denemeler: " << report.attemptCount << "  (yavaş: " << report.slowAttemptCount
              << ", tahminle: " << report.estimatedAttemptCount << ", aykırı/dışarıda: "
              << report.outlierCount << ")\n";

    std::cout << "Beklenen süreler: ";
    for (const BaselineUsed& baseline : report.baselines) {
        std::cout << baseline.taskType << " = "
                  << (baseline.expectedMinutes ? formatNumber(*baseline.expectedMinutes, 1) + " dk"
                                               : std::string("yok (tahmin)"))
                  << "   ";
    }
    std::cout << "\n";

    std::cout << "Kayıp: " << formatNumber(report.total.measuredMinutes, 0) << " dk ölçüm + "
              << formatNumber(report.total.estimatedMinutes, 0) << " dk tahmin\n";
    std::cout << "Dönem TL: " << tl(report.total.costTl) << " ağırlıksız, "
              << tl(report.total.weightedCostTl) << " güven ağırlıklı\n";
    std::cout << "YILLIK (ağırlıklı): " << tl(report.total.annualizedWeightedCostTl) << "\n";
    std::cout << "  Sınıflandırılmamış (yıllık): " << tl(plan.unclassifiedAnnualizedLossTl) << "\n";

    std::cout << "Öncelik listesi:\n";
    int rank = 1;
    for (const ImprovementRecommendation& item : plan.items) {
        std::cout << "  " << rank++ << ". [" << (item.recommended ? "ÖNERİLİR " : "önerilmez") << "] "
                  << "net fayda " << tl(item.score) << " | yıllık kayıp " << tl(item.annualizedWeightedLossTl)
                  << " × oran " << formatNumber(item.remediableRatio) << " - maliyet " << tl(item.solutionCostTl)
                  << " | " << item.title << " (" << toString(item.rootCause) << ")"
                  << (item.solutionCostMissing ? "  !maliyet girilmemiş olabilir" : "") << "\n";
    }
}

} // namespace

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // Windows konsolu Türkçe karakterleri doğru göstersin
#endif

    try {
        const std::string databasePath = argc > 1 ? argv[1] : "apppulse_demo.db";
        const unsigned seed = argc > 2 ? static_cast<unsigned>(std::stoul(argv[2])) : 42u;

        // Her çalıştırmada temiz başla: demo verisi her zaman yeniden üretilebilir.
        std::filesystem::remove(databasePath);
        SqliteDatabase database(databasePath);
        database.execute(readTextFile(APPPULSE_SCHEMA_PATH));

        std::cout << "######################################################\n"
                  << "#  SİMÜLE VERİ — gerçek bir şirkete ait değildir     #\n"
                  << "######################################################\n";
        const DemoSummary demo = seedDemoScenario(database, seed);
        std::cout << "Kurum: " << kDemoOrganizationName << "\n"
                  << "Kaynak: " << demo.sourceName << " (tohum " << seed << "), "
                  << demo.attemptCount << " deneme kaydedildi -> " << databasePath << "\n"
                  << "Analiz dönemi: " << kDemoAnalysisStart.toString() << " - "
                  << kDemoAnalysisEnd.toString() << " (hariç)\n";

        // --- Kompozisyon kökü: somut sınıflar burada bağlanıyor -------------------
        const SqliteTaskAttemptRepository attempts(database);
        const SqliteIssueRepository issues(database);
        const SqliteTaskBaselineRepository baselines(database);
        const SqliteAssumptionsRepository assumptionsRepository(database);

        const ManualBaselineCalculator manual(baselines);
        const MedianBaselineCalculator median;
        const FallbackBaselineCalculator baselineCalculator(manual, median);
        const TimeBasedCostCalculator costCalculator;
        const AnalyticsService analytics(attempts, baselineCalculator, costCalculator);

        const NetBenefitStrategy strategy;
        const ImprovementPlanner planner(strategy);

        const auto assumptions = assumptionsRepository.findByOrganization(demo.organizationId);
        if (!assumptions) {
            throw std::runtime_error("Kurumun varsayımları bulunamadı");
        }
        std::cout << "Varsayımlar: saatlik " << tl(assumptions->hourlyCost()) << ", yavaşlık eşiği "
                  << formatNumber(assumptions->slownessThreshold()) << ", aykırı > "
                  << formatNumber(assumptions->outlierMaxMinutes(), 0) << " dk\n";

        // --- Modül modül rapor ve plan --------------------------------------------
        std::vector<RankedRow> companyWide;
        double totalAnnual = 0.0;
        for (const DemoModule& module : demo.modules) {
            const ModuleLossReport report =
                analytics.analyzeModule(module.id, kDemoAnalysisStart, kDemoAnalysisEnd, *assumptions);
            const ImprovementPlan plan = planner.plan(report, issues.findByModule(module.id));
            printModuleReport(module.name, report, plan);

            totalAnnual += report.total.annualizedWeightedCostTl;
            for (const ImprovementRecommendation& item : plan.items) {
                companyWide.push_back({module.name, item});
            }
        }

        // --- Şirket geneli öncelik (tüm modüller) ---------------------------------
        std::sort(companyWide.begin(), companyWide.end(), [](const RankedRow& a, const RankedRow& b) {
            return a.item.score > b.item.score;
        });
        std::cout << "\n=== ŞİRKET GENELİ ===\n"
                  << "Toplam yıllık kayıp (ağırlıklı): " << tl(totalAnnual) << "\n"
                  << "Öncelik sırası:\n";
        int rank = 1;
        for (const RankedRow& row : companyWide) {
            std::cout << "  " << rank++ << ". " << (row.item.recommended ? "ÖNERİLİR " : "önerilmez")
                      << "  net " << tl(row.item.score) << "  (yıllık kayıp "
                      << tl(row.item.annualizedWeightedLossTl) << ")  " << row.moduleName << ": "
                      << row.item.title << "\n";
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "HATA: " << e.what() << "\n";
        return 1;
    }
}
