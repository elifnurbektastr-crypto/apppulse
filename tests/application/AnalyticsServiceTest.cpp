// AnalyticsService testleri: Tüm hesap zinciri (baseline -> kayıp -> dağıtma ->
// TL -> yıllıklandırma) VERİTABANI OLMADAN, sahte bağımlılıklarla test ediliyor.
//
// Ana test için elle hesaplanmış senaryo (300 TL/saat, 30 günlük dönem):
//
//   Deneme  İş türü          Süre   Beklenen  Sonuç
//   a)      stok_guncelleme  30 dk  12 dk     ölçüm 18 dk -> #1: 9 dk (OTOMATIK), sınıfsız: 9 dk (CALISAN)
//   b)      stok_guncelleme  22 dk  12 dk     ölçüm 10 dk -> sınıfsız: 10 dk (olaysız, OTOMATIK)
//   c)      stok_guncelleme  13 dk  12 dk     yavaş değil (13 < 15,96)
//   d)      stok_guncelleme  600 dk 12 dk     aykırı
//   e)      fatura           20 dk  yok       tahmin: 2 tekrar × 5 = 10 dk -> #2 (OTOMATIK)
//   f)      stok_guncelleme  dönem DIŞINDA    sayılmaz
//
//   Ağırlıklı TL:  #1: 9/60×300×0,9 = 40,5   #2: 10/60×300×0,9 = 45
//                  sınıfsız: 9/60×300×0,6 + 10/60×300×0,9 = 27 + 45 = 72
//                  toplam: 157,5
//   Yıllık (Tampon 14, hacme göre): geçmiş 15 Ekim – 1 Aralık 47 gün, 6 deneme -> yılda
//   6 × 365 / 47 = 46,6 deneme; dönemde 5 deneme -> çarpan 46,6 / 5 = 9,32 (eski × 365/30 = 12,17).
//   Ekim'in ikinci yarısında 1, Kasım'da 5 deneme: Kasım daha yoğun, yılı o kadar şişirmez.
//                  yıllık: 157,5 × 6 × 365 / (47 × 5) = 1.467,77

#include "application/AnalyticsService.h"

#include "application/MedianBaselineCalculator.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "support/AttemptFactory.h"
#include "support/FakeRepositories.h"   // FakeTaskAttemptRepository, FixedBaselineCalculator

#include <gtest/gtest.h>

#include <set>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::addScenarioEvents;
using apppulse::testing::FakeTaskAttemptRepository;
using apppulse::testing::FixedBaselineCalculator;
using apppulse::testing::makeAttempt;

namespace {

const DateTime kPeriodStart = DateTime::parse("2026-11-01T00:00:00");
const DateTime kPeriodEnd = DateTime::parse("2026-12-01T00:00:00");   // 30 gün
const Assumptions kAssumptions(300.0);

std::vector<TaskAttempt> scenarioAttempts()
{
    std::vector<TaskAttempt> attempts;

    TaskAttempt a = makeAttempt(30.0, TaskOutcome::BaskaYoldaTamamlandi);
    addScenarioEvents(a);
    a.events()[0]->setIssueId(1);                                   // hata -> sorun #1
    attempts.push_back(std::move(a));

    attempts.push_back(makeAttempt(22.0));                          // b) olaysız yavaş
    attempts.push_back(makeAttempt(13.0));                          // c) normal
    attempts.push_back(makeAttempt(600.0));                         // d) aykırı

    TaskAttempt e = makeAttempt(20.0, TaskOutcome::SistemdeTamamlandi, 1, "fatura");
    auto friction = std::make_unique<FrictionEvent>(
        apppulse::testing::kTestStart, DataSource::Otomatik, FrictionKind::Tekrar, 1, 2);
    friction->setIssueId(2);
    e.addEvent(std::move(friction));
    attempts.push_back(std::move(e));                               // e) baseline yok -> tahmin

    const DateTime october = DateTime::parse("2026-10-15T09:00:00");
    attempts.emplace_back(1, "stok_guncelleme", "u_test", october, october.plusMinutes(90),
                          TaskOutcome::SistemdeTamamlandi);         // f) dönem dışı
    return attempts;
}

// Ana senaryonun raporunu üretir (her test aynı kurulumu tekrar yazmasın).
ModuleLossReport analyzeScenario()
{
    const FakeTaskAttemptRepository repository(scenarioAttempts);
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const AnalyticsService service(repository, baseline, cost);
    return service.analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
}

} // namespace

TEST(AnalyticsServiceTest, CountsAttemptsByOutcome)
{
    const ModuleLossReport report = analyzeScenario();
    EXPECT_DOUBLE_EQ(30.0, report.periodDays);
    EXPECT_EQ(5, report.attemptCount);           // f dönem dışında
    EXPECT_EQ(2, report.slowAttemptCount);       // a, b
    EXPECT_EQ(1, report.estimatedAttemptCount);  // e
    EXPECT_EQ(1, report.outlierCount);           // d
}

TEST(AnalyticsServiceTest, SeparatesMeasuredFromEstimatedMinutes)
{
    const ModuleLossReport report = analyzeScenario();
    EXPECT_DOUBLE_EQ(28.0, report.total.measuredMinutes);    // 18 + 10
    EXPECT_DOUBLE_EQ(10.0, report.total.estimatedMinutes);   // fatura tahmini
    EXPECT_DOUBLE_EQ(38.0, report.total.totalMinutes());
}

TEST(AnalyticsServiceTest, ComputesRawWeightedAndAnnualizedTl)
{
    const ModuleLossReport report = analyzeScenario();
    EXPECT_DOUBLE_EQ(190.0, report.total.costTl);                     // 38/60 × 300
    EXPECT_DOUBLE_EQ(157.5, report.total.weightedCostTl);
    EXPECT_NEAR(157.5 * 6.0 * 365.0 / (47.0 * 5.0), report.total.annualizedWeightedCostTl, 1e-9);
    EXPECT_EQ(VolumeSource::PartialHistory, report.volume.source);
}

TEST(AnalyticsServiceTest, AllocatesToIssuesAndUnclassified)
{
    const ModuleLossReport report = analyzeScenario();

    ASSERT_EQ(2u, report.issues.size());
    // En pahalı önce: #2 (45 TL) > #1 (40,5 TL)
    EXPECT_EQ(2, report.issues[0].issueId);
    EXPECT_DOUBLE_EQ(45.0, report.issues[0].totals.weightedCostTl);
    EXPECT_DOUBLE_EQ(10.0, report.issues[0].totals.estimatedMinutes);
    EXPECT_EQ(1, report.issues[1].issueId);
    EXPECT_DOUBLE_EQ(40.5, report.issues[1].totals.weightedCostTl);
    EXPECT_DOUBLE_EQ(9.0, report.issues[1].totals.measuredMinutes);

    EXPECT_DOUBLE_EQ(19.0, report.unclassified.measuredMinutes);     // 9 + 10
    EXPECT_DOUBLE_EQ(72.0, report.unclassified.weightedCostTl);      // 27 + 45
}

TEST(AnalyticsServiceTest, PartsAddUpToTheTotal)
{
    // Sorunlar + sınıflandırılmamış = toplam. Hiçbir TL kaybolmamalı ya da iki kez sayılmamalı.
    const ModuleLossReport report = analyzeScenario();
    double sum = report.unclassified.weightedCostTl;
    for (const IssueLoss& issue : report.issues) {
        sum += issue.totals.weightedCostTl;
    }
    EXPECT_NEAR(report.total.weightedCostTl, sum, 1e-9);
}

TEST(AnalyticsServiceTest, ReportsWhichBaselinesWereUsed)
{
    // Şeffaflık: Hangi iş türünde hangi beklenen süre kullanıldı, hangisinde yoktu?
    const ModuleLossReport report = analyzeScenario();
    ASSERT_EQ(2u, report.baselines.size());
    EXPECT_EQ("fatura", report.baselines[0].taskType);              // std::set sıralı
    EXPECT_FALSE(report.baselines[0].expectedMinutes.has_value());
    EXPECT_EQ("stok_guncelleme", report.baselines[1].taskType);
    EXPECT_EQ(12.0, report.baselines[1].expectedMinutes);
}

TEST(AnalyticsServiceTest, AssumptionChangesFlowIntoTheReport)
{
    // Rakamlar saklanmadığı için varsayım değişince rapor tutarlı biçimde değişir.
    // Saatlik maliyet 2 katına çıkınca tüm TL'ler 2 katına çıkmalı.
    const FakeTaskAttemptRepository repository(scenarioAttempts);
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const AnalyticsService service(repository, baseline, cost);

    const Assumptions doubled(600.0);
    const ModuleLossReport report = service.analyzeModule(1, kPeriodStart, kPeriodEnd, doubled);
    EXPECT_DOUBLE_EQ(315.0, report.total.weightedCostTl);
}

TEST(AnalyticsServiceTest, BaselineUsesHistoryOutsideThePeriod)
{
    // Onaylanan karar 4b: Medyan, dönemle sınırlı değil; modülün tüm geçmişinden.
    // Ekimde 5 hatasız deneme (10-14 dk, medyan 12) + Kasımda tek bir 30 dk'lık deneme.
    // Yalnızca Kasım'a bakılsaydı baseline olmazdı (örnek yetersiz); geçmişle 12 dk bulunur.
    auto produce = [] {
        std::vector<TaskAttempt> attempts;
        const DateTime october = DateTime::parse("2026-10-10T09:00:00");
        for (double minutes : {10.0, 11.0, 12.0, 13.0, 14.0}) {
            attempts.emplace_back(1, "stok_guncelleme", "u_test", october,
                                  october.plusMinutes(minutes), TaskOutcome::SistemdeTamamlandi);
        }
        // Kasım denemesi BAŞKA YOLDA tamamlanmış: medyana girmez. (Sistemde tamamlanmış
        // ve olaysız olsaydı "hatasız" sayılıp medyana KENDİSİ de girerdi: 10..14 + 30
        // -> medyan 12,5. Bu, onaylanan uygunluk kuralının doğal sonucu; bu testin ilk
        // hâli tam da bunu gözden kaçırdığı için başarısız olmuştu.)
        attempts.push_back(makeAttempt(30.0, TaskOutcome::BaskaYoldaTamamlandi));
        return attempts;
    };
    const FakeTaskAttemptRepository repository(produce);
    const MedianBaselineCalculator median;
    const TimeBasedCostCalculator cost;
    const AnalyticsService service(repository, median, cost);

    const ModuleLossReport report = service.analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
    EXPECT_EQ(1, report.attemptCount);
    EXPECT_EQ(12.0, report.baselines[0].expectedMinutes);
    EXPECT_DOUBLE_EQ(18.0, report.total.measuredMinutes);
}

TEST(AnalyticsServiceTest, EmptyPeriodGivesZeroReport)
{
    const FakeTaskAttemptRepository repository([] { return std::vector<TaskAttempt>{}; });
    const MedianBaselineCalculator median;
    const TimeBasedCostCalculator cost;
    const AnalyticsService service(repository, median, cost);

    const ModuleLossReport report = service.analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
    EXPECT_EQ(0, report.attemptCount);
    EXPECT_DOUBLE_EQ(0.0, report.total.annualizedWeightedCostTl);
    EXPECT_TRUE(report.issues.empty());
}

TEST(AnalyticsServiceTest, InvalidPeriodIsRejected)
{
    const FakeTaskAttemptRepository repository([] { return std::vector<TaskAttempt>{}; });
    const MedianBaselineCalculator median;
    const TimeBasedCostCalculator cost;
    const AnalyticsService service(repository, median, cost);

    EXPECT_THROW(service.analyzeModule(1, kPeriodEnd, kPeriodStart, kAssumptions), DomainError);
    EXPECT_THROW(service.analyzeModule(1, kPeriodStart, kPeriodStart, kAssumptions), DomainError);
}

// --- Tampon 13 (S2): birlikte görülen sorunlar ------------------------------------------------

namespace {

void addIssueFriction(TaskAttempt& attempt, std::int64_t issueId)
{
    auto event = std::make_unique<FrictionEvent>(apppulse::testing::kTestStart, DataSource::Otomatik,
                                                 FrictionKind::Hata);
    event->setIssueId(issueId);
    attempt.addEvent(std::move(event));
}

const IssueLoss& issueById(const ModuleLossReport& report, std::int64_t id)
{
    for (const IssueLoss& issue : report.issues) {
        if (issue.issueId == id) {
            return issue;
        }
    }
    throw std::runtime_error("rapor sorunu yok");
}

} // namespace

TEST(AnalyticsServiceTest, CoOccurringLossFollowsTheSoloEffects)
{
    // Beklenen 12 dk (eşik 15,96). A (#1) tek başına 5 kez 22 dk -> 10 dk etki;
    // B (#2) tek başına 5 kez 12 dk -> yavaş değil, etki 0. Birlikte bir deneme 22 dk:
    // 10 dk kaybın tamamı A'ya. Eski kuralda 5 + 5 olurdu.
    const FakeTaskAttemptRepository repository([] {
        std::vector<TaskAttempt> attempts;
        for (int i = 0; i < 5; ++i) {
            TaskAttempt a = makeAttempt(22.0);
            addIssueFriction(a, 1);
            attempts.push_back(std::move(a));
            TaskAttempt b = makeAttempt(12.0);
            addIssueFriction(b, 2);
            attempts.push_back(std::move(b));
        }
        TaskAttempt both = makeAttempt(22.0);
        addIssueFriction(both, 1);
        addIssueFriction(both, 2);
        attempts.push_back(std::move(both));
        return attempts;
    });
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const ModuleLossReport report =
        AnalyticsService(repository, baseline, cost).analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);

    const IssueLoss& a = issueById(report, 1);
    EXPECT_DOUBLE_EQ(60.0, a.totals.measuredMinutes);   // 5 × 10 tek başına + 10 birlikte
    EXPECT_DOUBLE_EQ(0.0, a.totals.unseparatedMinutes);
    EXPECT_FALSE(a.totals.mostlyUnseparated());
    EXPECT_NE(Consistency::Inseparable, a.comparative.consistency);
    EXPECT_TRUE(std::none_of(report.issues.begin(), report.issues.end(),
                             [](const IssueLoss& i) { return i.issueId == 2; }));   // B pay almaz
}

TEST(AnalyticsServiceTest, AlwaysCoOccurringIssuesAreMarkedUnseparated)
{
    // A ve B hep birlikte: hiçbirinin tek başına etkisi yok -> eşit bölme, işaretli.
    const FakeTaskAttemptRepository repository([] {
        std::vector<TaskAttempt> attempts;
        for (int i = 0; i < 4; ++i) {
            TaskAttempt both = makeAttempt(22.0);
            addIssueFriction(both, 1);
            addIssueFriction(both, 2);
            attempts.push_back(std::move(both));
        }
        return attempts;
    });
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const ModuleLossReport report =
        AnalyticsService(repository, baseline, cost).analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);

    ASSERT_EQ(2u, report.issues.size());
    for (const IssueLoss& issue : report.issues) {
        EXPECT_DOUBLE_EQ(20.0, issue.totals.measuredMinutes);   // 4 × 10 / 2
        EXPECT_TRUE(issue.totals.mostlyUnseparated());
        // 13b: Kontrol iki sorunun ORTAK etkisini ölçer; yorumlanamaz -> "Belirsiz", oran yok.
        EXPECT_EQ(Consistency::Inseparable, issue.comparative.consistency);
        EXPECT_FALSE(issue.comparative.ratio.has_value());
    }
}

// --- Tampon 15 (S3): hafif yavaşlama, karşılaştırmalı düzeltme ------------------------------

namespace {

// 6 hatasız (12 dk) + 6 hatalı. Beklenen 12 dk, eşik 15,96: hatalı denemeler 'hatali' dk sürer.
ModuleLossReport analyzeMildSlowdown(double errorMinutes)
{
    const FakeTaskAttemptRepository repository([errorMinutes] {
        std::vector<TaskAttempt> attempts;
        for (int i = 0; i < 6; ++i) {
            attempts.push_back(makeAttempt(12.0));
            TaskAttempt error = makeAttempt(errorMinutes);
            addIssueFriction(error, 1);
            attempts.push_back(std::move(error));
        }
        return attempts;
    });
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    return AnalyticsService(repository, baseline, cost).analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
}

} // namespace

TEST(AnalyticsServiceTest, MissedMildSlowdownIsAddedAsAnEstimate)
{
    // Hatalı 14 dk: hepsi eşiğin altında, ölçülen kayıp 0. Kontrol: (14 − 12) × 6 = 12 dk,
    // atama düşük. Fark 12 dk tahmin olarak eklenir: 12/60 × 300 × 0,9 = 54 TL (dönem).
    // Sorun hiç pay almamış olsa da rapora girer (eskiden hiç görünmezdi).
    const ModuleLossReport report = analyzeMildSlowdown(14.0);
    const IssueLoss& issue = issueById(report, 1);
    EXPECT_DOUBLE_EQ(0.0, issue.totals.measuredMinutes);
    EXPECT_DOUBLE_EQ(12.0, issue.totals.estimatedMinutes);
    EXPECT_DOUBLE_EQ(12.0, issue.totals.comparativeAdjustmentMinutes);
    EXPECT_DOUBLE_EQ(54.0, issue.totals.weightedCostTl);
    EXPECT_DOUBLE_EQ(54.0, issue.totals.comparativeAdjustmentWeightedTl);
    EXPECT_NEAR(54.0 * report.volume.factor(), issue.totals.comparativeAdjustmentAnnualTl, 1e-9);
    EXPECT_DOUBLE_EQ(12.0, report.total.estimatedMinutes);   // toplama da girer
    // Kontrolün sonucu düzeltme öncesi hâliyle kalır.
    EXPECT_EQ(Consistency::AssignmentLow, issue.comparative.consistency);
    EXPECT_DOUBLE_EQ(0.0, issue.comparative.assignedMinutes);
}

TEST(AnalyticsServiceTest, ConsistentAssignmentIsNotAdjusted)
{
    // Hatalı 20 dk: hepsi yavaş, ölçülen 6 × 8 = 48 dk = karşılaştırmalı -> tutarlı, düzeltme yok.
    const ModuleLossReport report = analyzeMildSlowdown(20.0);
    const IssueLoss& issue = issueById(report, 1);
    EXPECT_DOUBLE_EQ(48.0, issue.totals.measuredMinutes);
    EXPECT_DOUBLE_EQ(0.0, issue.totals.comparativeAdjustmentMinutes);
    EXPECT_DOUBLE_EQ(0.0, issue.totals.estimatedMinutes);
    EXPECT_EQ(Consistency::Consistent, issue.comparative.consistency);
}

TEST(AnalyticsServiceTest, TooFewAttemptsAreNeverAdjusted)
{
    // 4 hatasız + 4 hatalı: "yetersiz veri" -> düzeltme yok, sorun rapora da girmez.
    const FakeTaskAttemptRepository repository([] {
        std::vector<TaskAttempt> attempts;
        for (int i = 0; i < 4; ++i) {
            attempts.push_back(makeAttempt(12.0));
            TaskAttempt error = makeAttempt(14.0);
            addIssueFriction(error, 1);
            attempts.push_back(std::move(error));
        }
        return attempts;
    });
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const ModuleLossReport report =
        AnalyticsService(repository, baseline, cost).analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
    EXPECT_TRUE(report.issues.empty());
    EXPECT_DOUBLE_EQ(0.0, report.total.estimatedMinutes);
}

TEST(AnalyticsServiceTest, CoOccurringIssueIsNotAdjustedEvenWithoutShares)
{
    // S2'nin etkisiz B'si: B hep A ile birlikte görülür, kendisi yavaşlatmaz. A'nın tek başına
    // etkisi biliniyor (5 × 10 dk), B'ninki 0 -> B pay almaz. B'nin hatalı denemeleri A yüzünden
    // yavaş olduğu için kontrol "atama düşük" derdi; ama hatalarının hepsi A ile birlikte, bu
    // yüzden düzeltme YAPILMAZ ve B rapora girmez.
    const FakeTaskAttemptRepository repository([] {
        std::vector<TaskAttempt> attempts;
        for (int i = 0; i < 6; ++i) {
            attempts.push_back(makeAttempt(12.0));            // hatasız
            TaskAttempt a = makeAttempt(22.0);
            addIssueFriction(a, 1);
            attempts.push_back(std::move(a));                 // A tek başına
            TaskAttempt b = makeAttempt(12.0);
            addIssueFriction(b, 2);
            attempts.push_back(std::move(b));                 // B tek başına, etkisiz
        }
        for (int i = 0; i < 12; ++i) {
            TaskAttempt both = makeAttempt(22.0);
            addIssueFriction(both, 1);
            addIssueFriction(both, 2);
            attempts.push_back(std::move(both));              // birlikte (B'nin hatalarının 2/3'ü)
        }
        return attempts;
    });
    const FixedBaselineCalculator baseline({{"stok_guncelleme", 12.0}});
    const TimeBasedCostCalculator cost;
    const ModuleLossReport report =
        AnalyticsService(repository, baseline, cost).analyzeModule(1, kPeriodStart, kPeriodEnd, kAssumptions);
    EXPECT_TRUE(std::none_of(report.issues.begin(), report.issues.end(),
                             [](const IssueLoss& i) { return i.issueId == 2; }));
    EXPECT_DOUBLE_EQ(0.0, report.total.estimatedMinutes);
}

// --- Tampon 18d: iş türü (ekran) kırılımı ------------------------------------------------------

TEST(AnalyticsServiceTest, TaskTypeBreakdownAddsUpToTheTotal)
{
    // Ana senaryo: stok_guncelleme (a, b) ve fatura (e). Sınıflandırılmamış kayıp da yerine yazılır.
    const ModuleLossReport report = analyzeScenario();
    double weighted = 0.0;
    double annual = 0.0;
    int attempts = 0;
    for (const TaskTypeLoss& place : report.byTaskType) {
        weighted += place.totals.weightedCostTl;
        annual += place.totals.annualizedWeightedCostTl;
        attempts += place.attemptCount;
    }
    EXPECT_NEAR(report.total.weightedCostTl, weighted, 1e-9);
    EXPECT_NEAR(report.total.annualizedWeightedCostTl, annual, 1e-9);
    EXPECT_EQ(report.attemptCount, attempts);
    ASSERT_EQ(2u, report.byTaskType.size());
    EXPECT_EQ("stok_guncelleme", report.byTaskType[0].taskType);   // 112,5 TL > fatura 45 TL
    EXPECT_DOUBLE_EQ(40.5 + 72.0, report.byTaskType[0].totals.weightedCostTl);
    EXPECT_EQ(std::set<std::int64_t>{1}, report.byTaskType[0].issueIds);
    EXPECT_EQ(std::set<std::int64_t>{2}, report.byTaskType[1].issueIds);
}

TEST(AnalyticsServiceTest, ComparativeAdjustmentIsPlacedWhereTheErrorsHappened)
{
    // S3 düzeltmesi (12 dk tahmin) de iş türüne yazılır: Yerlerin toplamı yine toplam kayıp.
    const ModuleLossReport report = analyzeMildSlowdown(14.0);
    ASSERT_EQ(1u, report.byTaskType.size());
    EXPECT_DOUBLE_EQ(12.0, report.byTaskType[0].totals.estimatedMinutes);
    EXPECT_NEAR(report.total.annualizedWeightedCostTl, report.byTaskType[0].totals.annualizedWeightedCostTl, 1e-9);
    EXPECT_EQ(1u, report.byTaskType[0].issueIds.count(1));
}
