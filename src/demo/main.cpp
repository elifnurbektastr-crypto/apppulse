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
#include "application/CsvReport.h"
#include "application/DisplayNames.h"
#include "application/EscapeCheckService.h"
#include "infrastructure/SqliteEscapeCheckRepository.h"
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

std::string paybackText(const Payback& p)
{
    switch (p.kind) {
    case PaybackKind::Immediate:          return "hemen";
    case PaybackKind::Months:             return formatNumber(p.months, 1) + " ay";
    case PaybackKind::LongerThanTenYears: return "10 yıldan uzun";
    case PaybackKind::Never:              return "geri ödenmez";
    }
    return "?";
}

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
                  << (item.solutionCostMissing ? "  !maliyet girilmemiş olabilir" : "") << "\n"
                  << "       -> " << item.action.title << " (" << item.action.owner << ")\n";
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
        SqliteTaskAttemptRepository attempts(database);   // const değil: kaçış servisi olay ekleyebilir
        const SqliteIssueRepository issues(database);
        const SqliteTaskBaselineRepository baselines(database);
        const SqliteAssumptionsRepository assumptionsRepository(database);
        const SqliteStructureRepository structure(database);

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

        // --- Modül modül rapor ve plan (ayrıntı) -----------------------------------
        for (const DemoModule& module : demo.modules) {
            const ModuleLossReport report =
                analytics.analyzeModule(module.id, kDemoAnalysisStart, kDemoAnalysisEnd, *assumptions);
            const ImprovementPlan plan = planner.plan(report, issues.findByModule(module.id));
            printModuleReport(module.name, report, plan);
        }

        // --- Şirket geneli: panelle AYNI kaynak (DashboardService) ----------------
        const ScenarioAnalyzer scenarios(analytics);
        const SqliteInterventionRepository interventions(database);
        const ImpactReportService impact(analytics, attempts, issues, interventions);
        const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
        const DashboardData data =
            dashboard.build(demo.applicationId, std::nullopt, kDemoAnalysisStart, kDemoAnalysisEnd, *assumptions);
        std::cout << "\n=== ŞİRKET GENELİ ===\n"
                  << "Toplam yıllık kayıp (ağırlıklı): " << tl(data.annualizedWeightedLossTl) << "\n"
                  << "Dönem kaybı: " << formatNumber(data.periodLostHours, 1) << " saat"
                  << ", ölçüme dayanan pay: %"
                  << (data.measuredShare ? formatNumber(*data.measuredShare * 100.0, 0) : std::string("-"))
                  << ", ağırlıklı/ağırlıksız: %"
                  << (data.weightedToRawRatio ? formatNumber(*data.weightedToRawRatio * 100.0, 0) : std::string("-"))
                  << "\n"
                  << "Öncelik sırası:\n";
        int rank = 1;
        for (const DashboardRow& row : data.priorities) {
            std::cout << "  " << rank++ << ". " << (row.item.recommended ? "ÖNERİLİR " : "önerilmez")
                      << "  net " << tl(row.item.score) << "  (yıllık kayıp "
                      << tl(row.item.annualizedWeightedLossTl) << ")  " << row.moduleName << ": "
                      << row.item.title << "  -> " << row.item.action.title << "\n"
                      << "       senaryo aralığı: " << tl(row.netBenefitTl.pessimistic) << " … "
                      << tl(row.netBenefitTl.optimistic) << "  [" << robustnessLabel(row.robustness) << "]"
                      << "  geri ödeme: " << paybackText(row.payback.expected) << " (kötümser "
                      << paybackText(row.payback.pessimistic) << ", iyimser "
                      << paybackText(row.payback.optimistic) << ")\n";
        }
        if (data.leakage) {
            std::cout << "Yatırım sızıntısı: %" << formatNumber(data.leakage->expected * 100.0, 1)
                      << " / yıl (aralık %" << formatNumber(data.leakage->pessimistic * 100.0, 1) << " – %"
                      << formatNumber(data.leakage->optimistic * 100.0, 1) << ", yatırım "
                      << tl(*data.investmentTl) << ")\n";
        } else {
            std::cout << "Yatırım sızıntısı: yatırım tutarı girilmemiş\n";
        }
        std::cout << "Yıllık kayıp aralığı: " << tl(data.annualLossRangeTl.pessimistic) << " … "
                  << tl(data.annualLossRangeTl.optimistic)
                  << "  (kötümser = düşük katsayı ve düşük oran birlikte: kötü durum sınırı, olasılık değil)\n";

        // --- Karşılaştırmalı kontrol (Tampon 9, Bölüm 7.3) ------------------------------
        std::cout << "\nKarşılaştırmalı kontrol (atanan ölçülmüş kayıp ↔ hatalı/hatasız medyan farkı; "
                     "korelasyon, kesin neden değil):\n";
        for (const DashboardRow& row : data.priorities) {
            const ComparativeCheck& c = row.comparative;
            std::cout << "  " << row.item.title << ": " << consistencyName(c.consistency) << "  (atanan "
                      << formatNumber(c.assignedMinutes, 0) << " dk, karşılaştırmalı "
                      << formatNumber(c.comparativeMinutes, 0) << " dk"
                      << (c.ratio ? ", oran " + formatNumber(*c.ratio, 2) : std::string()) << ")\n";
            for (const ComparisonPart& p : c.parts) {
                std::cout << "     " << p.taskType << ": hatasız " << p.cleanCount << " deneme, medyan "
                          << (p.cleanMedian ? formatNumber(*p.cleanMedian, 1) : std::string("-")) << " dk | hatalı "
                          << p.errorCount << " deneme, medyan "
                          << (p.errorMedian ? formatNumber(*p.errorMedian, 1) : std::string("-")) << " dk"
                          << (p.sufficient ? "" : "  (yetersiz veri)") << "\n";
            }
        }

        // --- Kök nedene göre kayıp (İş birimi 2) ------------------------------------
        std::cout << "\nKök nedene göre yıllık kayıp (sınıflandırılmış):\n";
        for (const RootCauseLoss& entry : data.lossByRootCause) {
            std::cout << "  " << toString(entry.rootCause) << ": " << tl(entry.annualizedWeightedLossTl)
                      << " (%" << (entry.share ? formatNumber(*entry.share * 100.0, 0) : std::string("-"))
                      << ", " << entry.issueCount << " sorun) -> " << entry.action.title << " — "
                      << entry.action.owner << "\n";
        }
        // --- Önce / sonra (Tampon) ------------------------------------------------------
        std::cout << "\nUygulanan iyileştirmeler (önce / sonra; korelasyon, kesin neden değil):\n";
        // Döngü değişkeni "impact" DEĞİL: yukarıdaki ImpactReportService nesnesinin adını gizlerdi (C4456).
        for (const InterventionImpact& row : data.interventions) {
            std::cout << "  " << row.issueTitle << " — " << row.appliedAt.toString().substr(0, 10)
                      << (row.note ? " (" + *row.note + ")" : std::string()) << "\n"
                      << "     önce " << tl(row.beforeAnnualLossTl) << "/yıl (" << formatNumber(row.beforeDays, 0)
                      << " gün, " << row.beforeAttempts << " deneme)  ->  sonra " << tl(row.afterAnnualLossTl)
                      << "/yıl (" << formatNumber(row.afterDays, 0) << " gün, " << row.afterAttempts
                      << " deneme)\n"
                      << "     gerçekleşen tasarruf " << tl(row.realizedAnnualSavingsTl) << "/yıl, tahmini "
                      << tl(row.estimatedAnnualSavingsTl) << "/yıl  ->  gerçekleşme: "
                      << (row.realizationRate ? "%" + formatNumber(*row.realizationRate * 100.0, 0)
                                              : std::string("yetersiz veri"))
                      << "\n     haftalık kayıp (TL, tam haftalar):";
            for (const WeeklyLoss& week : row.weekly) {
                std::cout << "  " << week.weekStart.toString().substr(5, 5) << " "
                          << formatNumber(week.weightedLossTl, 0)
                          << (week.weekStart < row.appliedAt ? "" : "*");
            }
            std::cout << "   (* = iyileştirmeden sonra)\n";
        }
        std::cout << "Teknik olmayan pay: %"
                  << (data.nonTechnicalShare ? formatNumber(*data.nonTechnicalShare * 100.0, 0) : std::string("-"))
                  << "  (her yavaşlık \"kodu düzeltin\" demek değildir)\n";

        // --- Şüpheli kaçışlar (Tampon 8) -------------------------------------------------
        SqliteEscapeCheckRepository escapeChecks(database);
        const EscapeCheckService escapes(attempts, baselineCalculator, escapeChecks);
        std::cout << "\nCevap bekleyen şüpheli kaçışlar (\"Bu işi başka yolla mı yaptın?\"):\n";
        std::size_t pendingCount = 0;
        for (const DemoModule& module : demo.modules) {
            for (const SuspectedEscape& s : escapes.pending(module.id, *assumptions)) {
                ++pendingCount;
                std::cout << "  " << s.startedAt.toString().substr(0, 16) << "  " << module.name << " / " << s.taskType
                          << "  " << s.userCode << "  "
                          << (s.reason == SuspicionReason::Abandoned ? "hata sonrası terk" : "2 kattan uzun")
                          << "  varsayılan " << formatNumber(s.estimatedMinutes, 0) << " dk × "
                          << formatNumber(assumptions->confidenceWeight(DataSource::SupheliKacis), 2) << "\n";
            }
        }
        std::cout << "  toplam: " << pendingCount << " (cevaplananlar escape_check tablosunda)\n";

        // --- CSV raporu (Tampon 7b): panelin Dosya menüsündekiyle aynı fonksiyon -----
        CsvReportContext context;
        context.organizationName = demo.organizationName;
        context.applicationName = demo.applicationName;
        context.sourceName = demo.sourceName;
        context.simulated = true;
        context.periodStart = kDemoAnalysisStart;
        context.periodEnd = kDemoAnalysisEnd;
        context.moduleFilter = "Tüm modüller";
        context.sortOrder = "Net fayda (ilk yıl)";
        context.assumptions = *assumptions;
        const std::string csvPath = suggestedCsvFileName(kDemoAnalysisStart, kDemoAnalysisEnd);
        // binary: "\r\n" olduğu gibi yazılsın (metin kipi Windows'ta "\r\r\n" yapardı).
        std::ofstream csvFile(csvPath, std::ios::binary);
        csvFile << buildPriorityCsv(data, context);
        std::cout << "\nCSV raporu yazıldı: " << csvPath << (csvFile ? "" : " (YAZILAMADI)") << "\n";
        return csvFile ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "HATA: " << e.what() << "\n";
        return 1;
    }
}
