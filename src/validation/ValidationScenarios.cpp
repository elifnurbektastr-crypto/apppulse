#include "validation/ValidationScenarios.h"

#include "application/AnalyticsService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/Assumptions.h"
#include "domain/FrictionEvent.h"
#include "domain/Issue.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>

namespace apppulse::validation {

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

constexpr double kHourlyCost = 300.0;   // demoyla aynı varsayım
const DateTime kHistoryStart(2026, 10, 1);
const DateTime kAnalysisStart(2026, 11, 1);
const DateTime kAnalysisEnd(2026, 12, 1);   // hariç
constexpr double kAnalysisDays = 30.0;

// --- Üretici yardımcıları -----------------------------------------------------------

class Random {
public:
    explicit Random(unsigned seed) : engine_(seed) {}
    double uniform(double low, double high) { return std::uniform_real_distribution<double>(low, high)(engine_); }
    bool chance(double probability) { return uniform(0.0, 1.0) < probability; }
    int integer(int low, int high) { return std::uniform_int_distribution<int>(low, high)(engine_); }

private:
    std::mt19937 engine_;
};

// Üretilen bir denemenin "gerçeği": hangi sorun gerçekte kaç dakika kaybettirdi.
struct TrueLoss {
    std::int64_t issueId = 0;
    double minutes = 0.0;
};

struct GeneratedAttempt {
    std::string taskType;
    double minutes = 0.0;                     // toplam süre (gözlenen)
    std::vector<std::int64_t> frictionIssues;   // sistemin gördüğü hata olayları
    std::vector<TrueLoss> truth;              // üreticinin bildiği gerçek kayıp
    std::optional<int> workUnits;             // Tampon 12: sistemin gördüğü iş büyüklüğü (varsa)
};

// Bir senaryonun üreticisi: Her iş günü ve iş türü için deneme üretir.
using AttemptGenerator = std::function<GeneratedAttempt(Random&, const std::string& taskType)>;

struct TaskSpec {
    std::string taskType;
    int perDayOctober = 0;
    int perDayNovember = 0;
};

struct IssueSpec {
    std::string title;
    std::int64_t id = 0;   // kaydedilince dolar
};

struct ScenarioSpec {
    std::string code;
    std::string name;
    std::string question;
    std::vector<std::string> issueTitles;     // id sırası: 1, 2, ...
    std::vector<TaskSpec> tasks;
    AttemptGenerator generate;
    // Gerçek yıllık kayıp = Kasım'daki gerçek kayıp × bu çarpan.
    // Hacim yıl boyunca sabitse 365 / 30; S4'te gerçek yıl hacmine göre.
    double trueAnnualFactor = 365.0 / kAnalysisDays;
    // Tampon 14: Geçmiş nereden başlasın (S4b: tam bir yıl) ve elle girilen yıllık hacim (S4c).
    DateTime historyStart = kHistoryStart;
    std::optional<double> manualAnnualAttempts;
};

// Ortak gürültü: Aynı işin süresi kişiden kişiye ±%15 değişir.
double noise(Random& rng)
{
    return rng.uniform(0.85, 1.15);
}

// --- Senaryolar (issue id'leri kayıt sırasına göre 1, 2, ...) ----------------------

ScenarioSpec scenarioBaseline()
{
    // S0: Demo simülatörünün mekanizması. Hata 2–4 kez tekrar ettirir, her tekrar 4–7 dk.
    ScenarioSpec s;
    s.code = "S0";
    s.name = "Temel (mevcut mekanizma)";
    s.question = "Kod doğru mu? Kural, verinin üretildiği mekanizmayla aynıysa gerçeği bulmalı.";
    s.issueTitles = {"Kayıt zaman aşımı", "Fatura ekranı hatası"};
    s.tasks = {{"stok_guncelleme", 12, 12}, {"fatura_kesme", 10, 10}};
    s.generate = [](Random& rng, const std::string& task) {
        GeneratedAttempt a;
        a.taskType = task;
        const bool stock = task == "stok_guncelleme";
        a.minutes = (stock ? 12.0 : 8.0) * noise(rng);
        if (rng.chance(stock ? 0.25 : 0.20)) {
            double extra = 0.0;
            for (int i = rng.integer(2, 4); i > 0; --i) {
                extra += rng.uniform(4.0, 7.0);
            }
            a.minutes += extra;
            a.frictionIssues.push_back(stock ? 1 : 2);
            a.truth.push_back({stock ? 1 : 2, extra});
        }
        return a;
    };
    return s;
}

ScenarioSpec scenarioHardTaskBias()
{
    // S1: İşlerin %30'u gizlice ZOR (hatasız da 1,8 kat uzun). Zor işte hata olasılığı %50,
    // kolayda %10. Hata GERÇEKTE yalnızca 6 dk ekler. Zorluk sistemde kayıtlı değil.
    ScenarioSpec s;
    s.code = "S1";
    s.name = "Zor iş yanlılığı";
    s.question = "Hata ile işin zorluğu karışıyor mu? (Zor işler hem daha çok hata alıyor hem uzun sürüyor.)";
    s.issueTitles = {"Kayıt zaman aşımı"};
    s.tasks = {{"stok_guncelleme", 20, 20}};
    s.generate = [](Random& rng, const std::string& task) {
        GeneratedAttempt a;
        a.taskType = task;
        const bool hard = rng.chance(0.30);
        a.minutes = 12.0 * (hard ? 1.8 : 1.0) * noise(rng);
        if (rng.chance(hard ? 0.50 : 0.10)) {
            const double extra = rng.uniform(5.0, 7.0);   // gerçek etki ≈ 6 dk
            a.minutes += extra;
            a.frictionIssues.push_back(1);
            a.truth.push_back({1, extra});
        }
        return a;
    };
    return s;
}

ScenarioSpec scenarioHardTaskBiasWithSize()
{
    // S1b (Tampon 12): S1'in AYNISI, tek fark: Sistem iş büyüklüğünü (kalem sayısı) görüyor.
    // Zorluk büyüklüğe YAKLAŞIK yansır: kolay işler 1–6, zor işler 5–12 kalem (5–6 örtüşür).
    // Süre büyüklüğe değil zorluğa bağlı; yani büyüklük zorluğun kusurlu bir göstergesi.
    ScenarioSpec s = scenarioHardTaskBias();
    s.code = "S1b";
    s.name = "Zor iş yanlılığı + iş büyüklüğü";
    s.question = "İş büyüklüğü (zorluğun kusurlu göstergesi) toplanırsa S1'deki şişme ne kadar azalır?";
    s.generate = [](Random& rng, const std::string& task) {
        GeneratedAttempt a;
        a.taskType = task;
        const bool hard = rng.chance(0.30);
        a.workUnits = hard ? rng.integer(5, 12) : rng.integer(1, 6);
        a.minutes = 12.0 * (hard ? 1.8 : 1.0) * noise(rng);
        if (rng.chance(hard ? 0.50 : 0.10)) {
            const double extra = rng.uniform(5.0, 7.0);
            a.minutes += extra;
            a.frictionIssues.push_back(1);
            a.truth.push_back({1, extra});
        }
        return a;
    };
    return s;
}

ScenarioSpec scenarioCoOccurring()
{
    // S2: A sorunu 10 dk yavaşlatır. B sorunu (ör. bir uyarı penceresi) A ile birlikte %80
    // görülür, tek başına %5; B HİÇ yavaşlatmaz. Kural kaybı olaylara eşit böler.
    ScenarioSpec s;
    s.code = "S2";
    s.name = "Aynı işte iki sorun";
    s.question = "Eşit bölme, kaybı hiç etkisi olmayan bir soruna da yazıyor mu?";
    s.issueTitles = {"A: Onay servisi yavaş", "B: Uyarı penceresi"};
    s.tasks = {{"siparis_olusturma", 15, 15}};
    s.generate = [](Random& rng, const std::string& task) {
        GeneratedAttempt a;
        a.taskType = task;
        a.minutes = 15.0 * noise(rng);
        const bool issueA = rng.chance(0.30);
        const bool issueB = issueA ? rng.chance(0.80) : rng.chance(0.05);
        if (issueA) {
            const double extra = rng.uniform(8.0, 12.0);
            a.minutes += extra;
            a.frictionIssues.push_back(1);
            a.truth.push_back({1, extra});
        }
        if (issueB) {
            a.frictionIssues.push_back(2);   // görülür ama kaybı yok
        }
        return a;
    };
    return s;
}

ScenarioSpec scenarioMildSlowdown()
{
    // S3: Hata işi yalnızca %20 uzatır (20 dk -> 24 dk). Yavaşlık eşiği 1,33: Çoğu hatalı
    // deneme "yavaş değil" sayılır ve ölçülen kaybı 0 olur.
    ScenarioSpec s;
    s.code = "S3";
    s.name = "Hafif yavaşlatma";
    s.question = "Eşiğin altında kalan yaygın, hafif yavaşlama görülüyor mu? Kontrol bunu yakalıyor mu?";
    s.issueTitles = {"Sayım ekranı ağır"};
    s.tasks = {{"sayim_girisi", 15, 15}};
    s.generate = [](Random& rng, const std::string& task) {
        GeneratedAttempt a;
        a.taskType = task;
        const double base = 20.0 * noise(rng);
        a.minutes = base;
        if (rng.chance(0.40)) {
            const double extra = base * 0.20;
            a.minutes += extra;
            a.frictionIssues.push_back(1);
            a.truth.push_back({1, extra});
        }
        return a;
    };
    return s;
}

ScenarioSpec scenarioSeasonality()
{
    // S4: S0'ın stok işi, ama Kasım yoğun ay: Ekim'de günde 10, Kasım'da günde 20 deneme.
    // Yılın diğer 11 ayı Ekim gibi. Gerçek yıllık kayıp = Kasım kaybı × (1 + 11 × 0,5) = × 6,5.
    // AppPulse ise Kasım'ı × 365 / 30 ≈ 12,2 ile yıllıklandırır.
    ScenarioSpec s = scenarioBaseline();
    s.code = "S4";
    s.name = "Mevsimsellik";
    s.question = "Bir aylık veriden yıllıklandırma yoğun bir ayda kaybı şişiriyor mu?";
    s.issueTitles = {"Kayıt zaman aşımı"};
    s.tasks = {{"stok_guncelleme", 10, 20}};
    s.trueAnnualFactor = 1.0 + 11.0 * 0.5;
    return s;
}

ScenarioSpec scenarioSeasonalityFullYear()
{
    // S4b (Tampon 14): Aynı mevsimsellik, ama bir yıllık geçmiş var (1 Aralık 2025'ten beri,
    // Kasım dışındaki her ay Ekim gibi). Yıllık hacim son 365 günden sayılır.
    ScenarioSpec s = scenarioSeasonality();
    s.code = "S4b";
    s.name = "Mevsimsellik + bir yıllık geçmiş";
    s.question = "Bir yıllık geçmiş varsa hacme göre yıllıklandırma gerçeği buluyor mu?";
    s.historyStart = DateTime(2025, 12, 1);
    return s;
}

ScenarioSpec scenarioSeasonalityManual()
{
    // S4c (Tampon 14): İki aylık veri, ama şirket yıllık iş sayısını biliyor (ERP raporu):
    // Kasım 2026'da 21 iş günü × 20 = 420 iş; yıl bunun 6,5 katı = 2.730 iş.
    ScenarioSpec s = scenarioSeasonality();
    s.code = "S4c";
    s.name = "Mevsimsellik + elle girilen yıllık hacim";
    s.question = "Yıllık iş sayısı elle girilirse iki aylık veriyle de gerçek bulunuyor mu?";
    s.manualAnnualAttempts = 420.0 * 6.5;
    return s;
}

// --- Çalıştırıcı -------------------------------------------------------------------

std::string readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Şema dosyası okunamadı: " + path);
    }
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

ScenarioResult runScenario(const ScenarioSpec& spec, const std::string& schema, unsigned seed)
{
    SqliteDatabase db(":memory:");
    db.execute(schema);

    SqliteStructureRepository structure(db);
    Organization organization("Doğrulama " + spec.code);
    structure.save(organization);
    Application app(*organization.id(), "ERP");
    structure.save(app);
    Module module(*app.id(), "Deney");
    structure.save(module);
    const std::int64_t moduleId = *module.id();

    SqliteIssueRepository issues(db);
    std::vector<std::int64_t> issueIds;   // senaryodaki 1, 2, ... -> veritabanı id'si
    for (const std::string& title : spec.issueTitles) {
        Issue issue(moduleId, title, "deney", RootCause::TeknikHata);
        issues.save(issue);
        issueIds.push_back(*issue.id());
    }
    auto dbIssue = [&](std::int64_t scenarioId) { return issueIds.at(static_cast<std::size_t>(scenarioId - 1)); };

    // Denemeleri üret ve kaydet; Kasım'daki gerçek kaybı sorun başına topla.
    Random rng(seed);
    std::map<std::int64_t, double> truthNovember;
    SqliteTaskAttemptRepository attempts(db);
    db.execute("PRAGMA synchronous = OFF;");
    for (DateTime day = spec.historyStart; day < kAnalysisEnd; day = day.plusMinutes(24 * 60)) {
        if (day.isoWeekday() >= 6) {
            continue;   // hafta sonu yok
        }
        const bool november = !(day < kAnalysisStart);
        for (const TaskSpec& task : spec.tasks) {
            const int count = november ? task.perDayNovember : task.perDayOctober;
            for (int i = 0; i < count; ++i) {
                const GeneratedAttempt generated = spec.generate(rng, task.taskType);
                const DateTime start = day.plusMinutes(rng.uniform(8.5 * 60, 17.0 * 60));
                TaskAttempt attempt(moduleId, task.taskType, "val-u" + std::to_string(rng.integer(1, 12)), start,
                                    start.plusMinutes(generated.minutes), TaskOutcome::SistemdeTamamlandi);
                attempt.setWorkUnits(generated.workUnits);
                for (std::int64_t issueId : generated.frictionIssues) {
                    auto event = std::make_unique<FrictionEvent>(start.plusMinutes(1.0), DataSource::Otomatik,
                                                                 FrictionKind::Hata, 2, 2);
                    event->setIssueId(dbIssue(issueId));
                    attempt.addEvent(std::move(event));
                }
                attempts.save(attempt);
                if (november) {
                    for (const TrueLoss& loss : generated.truth) {
                        truthNovember[dbIssue(loss.issueId)] += loss.minutes;
                    }
                }
            }
        }
    }
    db.execute("PRAGMA synchronous = FULL;");

    // AppPulse'un gerçek hesap zinciri (demo ve panelle aynı sınıflar).
    const SqliteTaskBaselineRepository baselines(db);
    const ManualBaselineCalculator manual(baselines);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator baseline(manual, median);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const Assumptions assumptions(kHourlyCost);
    const ModuleLossReport report = analytics.analyzeModule(moduleId, kAnalysisStart, kAnalysisEnd, assumptions,
                                                            AnnualizationInput{spec.manualAnnualAttempts, std::nullopt});

    ScenarioResult result;
    result.code = spec.code;
    result.name = spec.name;
    result.question = spec.question;
    result.volume = report.volume;
    for (std::size_t i = 0; i < issueIds.size(); ++i) {
        IssueComparison c;
        c.issueTitle = spec.issueTitles[i];
        c.trueMinutes = truthNovember[issueIds[i]];
        const auto found = std::find_if(report.issues.begin(), report.issues.end(),
                                        [&](const IssueLoss& l) { return l.issueId == issueIds[i]; });
        if (found != report.issues.end()) {
            c.measuredMinutes = found->totals.totalMinutes();
            c.consistency = found->comparative.consistency;
            c.comparativeRatio = found->comparative.ratio;
            c.comparativeMinutes = found->comparative.comparativeMinutes;
        }
        c.trueAnnualTl = c.trueMinutes / 60.0 * kHourlyCost * spec.trueAnnualFactor;
        // Tampon 14: AppPulse'un kendi yıllık çarpanı (hacme göre), artık × 365 / gün değil.
        c.appAnnualTl = c.measuredMinutes / 60.0 * kHourlyCost * report.volume.factor();
        c.relativeError = c.trueAnnualTl > 0.0 ? (c.appAnnualTl - c.trueAnnualTl) / c.trueAnnualTl : c.appAnnualTl;
        result.issues.push_back(c);
    }
    // Sıralama korunuyor mu? (iki ya da daha çok sorunlu senaryolarda)
    for (std::size_t i = 0; i + 1 < result.issues.size(); ++i) {
        for (std::size_t j = i + 1; j < result.issues.size(); ++j) {
            const bool trueOrder = result.issues[i].trueAnnualTl >= result.issues[j].trueAnnualTl;
            const bool appOrder = result.issues[i].appAnnualTl >= result.issues[j].appAnnualTl;
            if (trueOrder != appOrder) {
                result.rankingPreserved = false;
            }
        }
    }
    return result;
}

} // namespace (anonim)

std::vector<ScenarioResult> runValidation(const std::string& schemaPath, unsigned seed)
{
    const std::string schema = readFile(schemaPath);
    std::vector<ScenarioResult> results;
    // Her senaryo kendi tohumuyla: biri değişse diğerlerinin rastgele sayıları kaymaz.
    // S1b, S1 ile AYNI tohumu kullanır: tek fark iş büyüklüğü bilgisi olsun (adil karşılaştırma).
    // Not: Büyüklük ayrı bir rastgele sayı çektiği için S1b'nin deneme dizisi S1'inkiyle birebir aynı değildir.
    const std::vector<std::pair<ScenarioSpec, unsigned>> scenarios = {
        {scenarioBaseline(), seed},           {scenarioHardTaskBias(), seed + 1},
        {scenarioHardTaskBiasWithSize(), seed + 1}, {scenarioCoOccurring(), seed + 2},
        {scenarioMildSlowdown(), seed + 3},   {scenarioSeasonality(), seed + 4},
        // S4b ve S4c, S4 ile aynı tohum: Kasım verisi aynı kalsın, yalnızca hacim bilgisi değişsin.
        {scenarioSeasonalityFullYear(), seed + 4}, {scenarioSeasonalityManual(), seed + 4}};
    for (const auto& [spec, scenarioSeed] : scenarios) {
        results.push_back(runScenario(spec, schema, scenarioSeed));
    }
    return results;
}

} // namespace apppulse::validation
