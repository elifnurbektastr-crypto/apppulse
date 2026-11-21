// Beklenen süre (baseline) stratejilerinin testleri: Medyan, Manuel ve
// "önce manuel, yoksa medyan" birleşimi.
//
// ÖNEMLİ: Bu dosyada VERİTABANI YOK. Manuel yöntemin depoya ihtiyacı var;
// ona bellekte çalışan sahte (fake) bir depo veriyoruz. Bu, Dependency
// Inversion'ın somut faydası: Hesap kodu SQLite olmadan test edilebiliyor.

#include "application/FallbackBaselineCalculator.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "domain/DomainError.h"
#include "domain/ITaskBaselineRepository.h"
#include "support/AttemptFactory.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::addScenarioEvents;
using apppulse::testing::makeAttempt;
using apppulse::testing::makeOpenAttempt;

namespace {

const std::string kTask = "stok_guncelleme";

// --- Sahte depo: ITaskBaselineRepository'yi bir vektörle uygular ---------------
class FakeTaskBaselineRepository final : public ITaskBaselineRepository {
public:
    std::optional<TaskBaseline> find(std::int64_t moduleId, const std::string& taskType) const override
    {
        const auto it = std::find_if(rows_.begin(), rows_.end(), [&](const TaskBaseline& b) {
            return b.moduleId() == moduleId && b.taskType() == taskType;
        });
        if (it == rows_.end()) {
            return std::nullopt;
        }
        return *it;
    }
    std::vector<TaskBaseline> findByModule(std::int64_t /*moduleId*/) const override { return rows_; }
    void save(const TaskBaseline& baseline) override { rows_.push_back(baseline); }
    void remove(std::int64_t /*moduleId*/, const std::string& /*taskType*/) override { rows_.clear(); }

private:
    std::vector<TaskBaseline> rows_;
};

// Medyan için 5 uygun deneme: 10, 11, 12, 13, 14 dk -> medyan 12
std::vector<TaskAttempt> fiveCleanAttempts()
{
    std::vector<TaskAttempt> attempts;
    for (double minutes : {14.0, 10.0, 12.0, 11.0, 13.0}) {
        attempts.push_back(makeAttempt(minutes));
    }
    return attempts;
}

const Assumptions kAssumptions(300.0);

} // namespace

// --- MedianBaselineCalculator ----------------------------------------------------

TEST(MedianBaselineCalculatorTest, MedianOfEligibleAttempts)
{
    const MedianBaselineCalculator calculator;
    EXPECT_EQ(12.0, calculator.expectedMinutes(1, kTask, fiveCleanAttempts(), kAssumptions));
}

TEST(MedianBaselineCalculatorTest, IneligibleAttemptsAreIgnored)
{
    // Uygun 5 denemeye, medyanı bozacak ama UYGUN OLMAYAN denemeler ekliyoruz.
    // Hiçbiri hesaba girmemeli; sonuç yine 12 olmalı.
    std::vector<TaskAttempt> attempts = fiveCleanAttempts();

    TaskAttempt withEvents = makeAttempt(90.0);          // olaylı (hatalı) deneme
    addScenarioEvents(withEvents);
    attempts.push_back(std::move(withEvents));
    attempts.push_back(makeAttempt(90.0, TaskOutcome::BaskaYoldaTamamlandi));   // sistemde bitmedi
    attempts.push_back(makeAttempt(90.0, TaskOutcome::Terk));
    attempts.push_back(makeAttempt(90.0, TaskOutcome::SistemdeTamamlandi, 2));            // başka modül
    attempts.push_back(makeAttempt(90.0, TaskOutcome::SistemdeTamamlandi, 1, "fatura"));  // başka iş türü
    attempts.push_back(makeAttempt(600.0));              // aykırı (> 480 dk)
    attempts.push_back(makeAttempt(0.0));                // sıfır süre
    attempts.push_back(makeOpenAttempt());               // süresi bilinmiyor

    const MedianBaselineCalculator calculator;
    EXPECT_EQ(12.0, calculator.expectedMinutes(1, kTask, attempts, kAssumptions));
}

TEST(MedianBaselineCalculatorTest, TooFewSamplesGivesNoBaseline)
{
    std::vector<TaskAttempt> four;
    for (double minutes : {10.0, 11.0, 12.0, 13.0}) {
        four.push_back(makeAttempt(minutes));
    }
    const MedianBaselineCalculator calculator;   // varsayılan en az 5
    EXPECT_FALSE(calculator.expectedMinutes(1, kTask, four, kAssumptions).has_value());

    const MedianBaselineCalculator lenient(4);   // eşik ayarlanabilir
    EXPECT_EQ(11.5, lenient.expectedMinutes(1, kTask, four, kAssumptions));
}

TEST(MedianBaselineCalculatorTest, OutlierRuleFollowsTheAssumption)
{
    // Aykırı sınırı 480'den 13'e düşürülürse 14 dakikalık deneme de aykırı olur.
    Assumptions strict(300.0);
    strict.setOutlierMaxMinutes(13.0);
    const MedianBaselineCalculator calculator(4);
    EXPECT_EQ(11.5, calculator.expectedMinutes(1, kTask, fiveCleanAttempts(), strict));   // 10,11,12,13
}

TEST(MedianBaselineCalculatorTest, ZeroMinimumSampleSizeIsRejected)
{
    EXPECT_THROW(MedianBaselineCalculator(0), DomainError);
}

// --- ManualBaselineCalculator (sahte depo ile) -------------------------------------

TEST(ManualBaselineCalculatorTest, ReturnsManagerValue)
{
    FakeTaskBaselineRepository repository;
    repository.save(TaskBaseline(1, kTask, 15.0, BaselineMethod::Manuel));
    const ManualBaselineCalculator calculator(repository);

    EXPECT_EQ(15.0, calculator.expectedMinutes(1, kTask, {}, kAssumptions));
    EXPECT_FALSE(calculator.expectedMinutes(1, "fatura", {}, kAssumptions).has_value());
}

TEST(ManualBaselineCalculatorTest, MedianRowsAreNotUsedAsManualValues)
{
    // Onaylanan karar 3: MEDYAN satırı "medyan kullan" demektir, içindeki sayı okunmaz.
    FakeTaskBaselineRepository repository;
    repository.save(TaskBaseline(1, kTask, 99.0, BaselineMethod::Medyan));
    const ManualBaselineCalculator calculator(repository);

    EXPECT_FALSE(calculator.expectedMinutes(1, kTask, {}, kAssumptions).has_value());
}

// --- FallbackBaselineCalculator: "önce manuel, yoksa medyan" -----------------------

TEST(FallbackBaselineCalculatorTest, PrefersManualValue)
{
    FakeTaskBaselineRepository repository;
    repository.save(TaskBaseline(1, kTask, 15.0, BaselineMethod::Manuel));
    const ManualBaselineCalculator manual(repository);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator calculator(manual, median);

    EXPECT_EQ(15.0, calculator.expectedMinutes(1, kTask, fiveCleanAttempts(), kAssumptions));
}

TEST(FallbackBaselineCalculatorTest, FallsBackToMedianWhenNoManualValue)
{
    FakeTaskBaselineRepository repository;   // boş
    const ManualBaselineCalculator manual(repository);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator calculator(manual, median);

    EXPECT_EQ(12.0, calculator.expectedMinutes(1, kTask, fiveCleanAttempts(), kAssumptions));
}

TEST(FallbackBaselineCalculatorTest, NoBaselineWhenNeitherMethodHasAnswer)
{
    FakeTaskBaselineRepository repository;
    const ManualBaselineCalculator manual(repository);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator calculator(manual, median);

    EXPECT_FALSE(calculator.expectedMinutes(1, kTask, {}, kAssumptions).has_value());
}

TEST(FallbackBaselineCalculatorTest, UsableThroughTheStrategyInterface)
{
    // Kayıp hesabını yapacak kod yalnızca IBaselineCalculator görür.
    FakeTaskBaselineRepository repository;
    const ManualBaselineCalculator manual(repository);
    const MedianBaselineCalculator median;
    const FallbackBaselineCalculator fallback(manual, median);

    const IBaselineCalculator& strategy = fallback;
    EXPECT_EQ(12.0, strategy.expectedMinutes(1, kTask, fiveCleanAttempts(), kAssumptions));
}
