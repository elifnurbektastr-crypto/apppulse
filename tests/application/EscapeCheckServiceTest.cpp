// Tampon 8b: şüpheli kaçış kuralları, kayıp dağıtma istisnası ve EscapeCheckService.

#include "application/EscapeCheckService.h"

#include "application/LossAllocation.h"
#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

#include <memory>

using namespace apppulse::application;
using namespace apppulse::domain;
using namespace apppulse::testing;

namespace {

const Assumptions kAssumptions(300.0);
const DateTime kStart(2026, 11, 2, 9, 0, 0);

// minutes: deneme süresi; friction: hata olayı (sorun 1) olsun mu; escape: kaçış olayı kaynağı (yoksa boş).
TaskAttempt makeAttempt(std::int64_t id, double minutes, TaskOutcome outcome, bool friction,
                        std::optional<DataSource> escape = std::nullopt, double escapeMinutes = 15.0,
                        const std::string& taskType = "stok_guncelleme")
{
    TaskAttempt attempt(1, taskType, "u1", kStart, kStart.plusMinutes(minutes), outcome);
    attempt.setId(id);
    if (friction) {
        auto event = std::make_unique<FrictionEvent>(kStart.plusMinutes(2), DataSource::Otomatik, FrictionKind::Hata, 2, 3);
        event->setIssueId(1);
        attempt.addEvent(std::move(event));
    }
    if (escape) {
        auto event = std::make_unique<WorkaroundEvent>(kStart.plusMinutes(minutes), *escape, "Excel", escapeMinutes);
        event->setIssueId(1);
        event->setId(500 + id);
        attempt.addEvent(std::move(event));
    }
    return attempt;
}

} // namespace

// --- Kayıp dağıtma istisnası (VARSAYIMLAR Bölüm 5, Tampon 8) ---------------------

TEST(EscapeAllocationTest, SuspicionDoesNotDiluteTheMeasuredLoss)
{
    // 30 dk ölçülen kayıp, hata (0,9) + şüpheli kaçış (0,3). Şüphe eşit bölmeye katılsaydı
    // ağırlıklı kayıp 27'den 18'e düşerdi. Kural: Ölçülen kaybın tamamı gözlenen hataya.
    const TaskAttempt attempt = makeAttempt(1, 42.0, TaskOutcome::SistemdeTamamlandi, true, DataSource::SupheliKacis);
    const auto shares = allocateLoss(attempt, {30.0, LossBasis::Measured}, kAssumptions);
    ASSERT_EQ(1u, shares.size());
    EXPECT_DOUBLE_EQ(30.0, shares[0].minutes);
    EXPECT_EQ(DataSource::Otomatik, shares[0].source);
    EXPECT_EQ(LossBasis::Measured, shares[0].basis);
}

TEST(EscapeAllocationTest, AbandonedAttemptAddsTheOutsideTimeOnTop)
{
    // Terk edilen iş kısa sürdü (yavaş değil): ölçülen kayıp 0. Şüpheli kaçışın 15 dk'sı
    // ÜSTÜNE eklenir, kendi kaynağıyla (0,3) ve tahmin dayanağıyla.
    const TaskAttempt attempt = makeAttempt(1, 5.0, TaskOutcome::Terk, true, DataSource::SupheliKacis, 15.0);
    const auto shares = allocateLoss(attempt, {0.0, LossBasis::NotSlow}, kAssumptions);
    ASSERT_EQ(1u, shares.size());
    EXPECT_DOUBLE_EQ(15.0, shares[0].minutes);
    EXPECT_EQ(DataSource::SupheliKacis, shares[0].source);
    EXPECT_EQ(LossBasis::Estimated, shares[0].basis);
    EXPECT_EQ(1, shares[0].issueId);
}

TEST(EscapeAllocationTest, ConfirmedEscapeOnAnAbandonedAttemptAlsoAddsOnTop)
{
    // Ölçülen 10 dk hataya; teyitli 25 dk Excel üstüne (çalışan bildirimi, 0,6).
    const TaskAttempt attempt = makeAttempt(1, 30.0, TaskOutcome::Terk, true, DataSource::CalisanBildirimi, 25.0);
    const auto shares = allocateLoss(attempt, {10.0, LossBasis::Measured}, kAssumptions);
    ASSERT_EQ(2u, shares.size());
    EXPECT_DOUBLE_EQ(10.0, shares[0].minutes);
    EXPECT_EQ(LossBasis::Measured, shares[0].basis);
    EXPECT_DOUBLE_EQ(25.0, shares[1].minutes);
    EXPECT_EQ(DataSource::CalisanBildirimi, shares[1].source);
    EXPECT_EQ(LossBasis::Estimated, shares[1].basis);
}

TEST(EscapeAllocationTest, EscapeCompletedElsewhereKeepsTheOldEqualSplit)
{
    // "Başka yolda tamamlandı": Excel süresi ölçülen sürenin İÇİNDE; kural değişmedi.
    const TaskAttempt attempt =
        makeAttempt(1, 40.0, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::CalisanBildirimi, 20.0);
    const auto shares = allocateLoss(attempt, {30.0, LossBasis::Measured}, kAssumptions);
    ASSERT_EQ(2u, shares.size());
    EXPECT_DOUBLE_EQ(15.0, shares[0].minutes);
    EXPECT_DOUBLE_EQ(15.0, shares[1].minutes);
}

TEST(EscapeAllocationTest, OutlierIgnoresEverything)
{
    const TaskAttempt attempt = makeAttempt(1, 5.0, TaskOutcome::Terk, true, DataSource::SupheliKacis);
    EXPECT_TRUE(allocateLoss(attempt, {0.0, LossBasis::Outlier}, kAssumptions).empty());
}

// --- Şüphe kuralı --------------------------------------------------------------

TEST(SuspicionRuleTest, AbandonedAfterAnErrorIsSuspicious)
{
    EXPECT_EQ(SuspicionReason::Abandoned, suspicionReason(makeAttempt(1, 5.0, TaskOutcome::Terk, true), 12.0));
    EXPECT_EQ(SuspicionReason::Abandoned,
              suspicionReason(makeAttempt(1, 5.0, TaskOutcome::Terk, true), std::nullopt));   // beklenen süre gerekmez
}

TEST(SuspicionRuleTest, TooLongMeansMoreThanTwiceTheExpectedTime)
{
    EXPECT_EQ(SuspicionReason::TooLong,
              suspicionReason(makeAttempt(1, 25.0, TaskOutcome::SistemdeTamamlandi, true), 12.0));
    EXPECT_FALSE(suspicionReason(makeAttempt(1, 24.0, TaskOutcome::SistemdeTamamlandi, true), 12.0));   // tam 2 kat değil
    EXPECT_FALSE(suspicionReason(makeAttempt(1, 99.0, TaskOutcome::SistemdeTamamlandi, true), std::nullopt));
}

TEST(SuspicionRuleTest, NoErrorOrAnExistingEscapeMeansNothingToAsk)
{
    EXPECT_FALSE(suspicionReason(makeAttempt(1, 5.0, TaskOutcome::Terk, false), 12.0));   // hata yok
    EXPECT_FALSE(suspicionReason(makeAttempt(1, 5.0, TaskOutcome::Terk, true, DataSource::CalisanBildirimi), 12.0));
    EXPECT_FALSE(suspicionReason(makeAttempt(1, 5.0, TaskOutcome::Terk, true, DataSource::SupheliKacis), 12.0));
}

TEST(SuspicionRuleTest, EscapeMinutesAreTheMedianOfConfirmedEscapes)
{
    std::vector<TaskAttempt> attempts;
    attempts.push_back(makeAttempt(1, 40, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::CalisanBildirimi, 10.0));
    attempts.push_back(makeAttempt(2, 40, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::Dogrulanmis, 30.0));
    attempts.push_back(makeAttempt(3, 40, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::CalisanBildirimi, 20.0));
    attempts.push_back(makeAttempt(4, 40, TaskOutcome::Terk, true, DataSource::SupheliKacis, 99.0));   // şüphe sayılmaz
    attempts.push_back(makeAttempt(5, 40, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::CalisanBildirimi, 90.0,
                                   "fatura_kesme"));   // başka iş türü
    EXPECT_DOUBLE_EQ(20.0, estimatedEscapeMinutes("stok_guncelleme", attempts));
    EXPECT_DOUBLE_EQ(kDefaultEscapeMinutes, estimatedEscapeMinutes("sayim_girisi", attempts));
}

// --- EscapeCheckService (sahte depolarla) -------------------------------------

namespace {

std::vector<TaskAttempt> serviceScenario()
{
    std::vector<TaskAttempt> attempts;
    attempts.push_back(makeAttempt(1, 5.0, TaskOutcome::Terk, true));                     // şüpheli: terk
    attempts.push_back(makeAttempt(2, 30.0, TaskOutcome::SistemdeTamamlandi, true));      // şüpheli: 2,5 kat
    attempts.push_back(makeAttempt(3, 14.0, TaskOutcome::SistemdeTamamlandi, true));      // değil
    attempts.push_back(makeAttempt(4, 5.0, TaskOutcome::Terk, true));                     // terk ama cevaplandı
    attempts.push_back(makeAttempt(5, 40.0, TaskOutcome::BaskaYoldaTamamlandi, true, DataSource::CalisanBildirimi,
                                   24.0));                                                // teyitli kaçış
    attempts.push_back(makeAttempt(6, 5.0, TaskOutcome::Terk, true, DataSource::SupheliKacis, 15.0));   // bekleyen
    return attempts;
}

} // namespace

TEST(EscapeCheckServiceTest, DetectAddsSuspectedEventsOnlyForNewSuspicions)
{
    FakeTaskAttemptRepository attempts{serviceScenario};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    FakeEscapeCheckRepository checks({EscapeCheck(4, EscapeAnswer::Hayir, DateTime(2026, 11, 3))});
    EscapeCheckService service(attempts, baseline, checks);

    EXPECT_EQ(2, service.detect(1, kAssumptions));   // #1 ve #2; #4 cevaplanmış, #6'da zaten var
    ASSERT_EQ(2u, attempts.added().size());
    const auto& first = attempts.added()[0];
    EXPECT_EQ(1, first.attemptId);
    EXPECT_EQ(EventType::Workaround, first.type);
    EXPECT_EQ(DataSource::SupheliKacis, first.source);
    EXPECT_EQ(1, first.issueId);                     // hatanın sorunu
    EXPECT_DOUBLE_EQ(24.0, first.minutes);           // teyitli tek kaçışın medyanı
    EXPECT_EQ(kStart.plusMinutes(5.0), first.occurredAt);   // denemenin bitişi
    EXPECT_EQ(2, attempts.added()[1].attemptId);
}

TEST(EscapeCheckServiceTest, PendingListsUnansweredSuspicionsWithTheirReason)
{
    FakeTaskAttemptRepository attempts{serviceScenario};
    FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    FakeEscapeCheckRepository checks;
    const EscapeCheckService service(attempts, baseline, checks);

    const auto pending = service.pending(1, kAssumptions);
    ASSERT_EQ(1u, pending.size());   // yalnızca #6'nın şüpheli olayı var
    EXPECT_EQ(6, pending[0].attemptId);
    EXPECT_EQ(506, pending[0].suspectedEventId);
    EXPECT_EQ(SuspicionReason::Abandoned, pending[0].reason);
    EXPECT_EQ("u1", pending[0].userCode);
    EXPECT_DOUBLE_EQ(12.0, *pending[0].expectedMinutes);
    EXPECT_DOUBLE_EQ(15.0, pending[0].estimatedMinutes);
}

// --- Yönetici özeti ve çalışan ekranı (onaylı tasarım: kimliksiz toplu görünüm) --------

namespace {

TaskAttempt escapeAttempt(std::int64_t id, const std::string& taskType, const std::string& user,
                          std::optional<DataSource> escape, const std::string& tool = "Excel", double minutes = 0.0)
{
    TaskAttempt attempt(1, taskType, user, kStart.plusMinutes(id * 60.0), kStart.plusMinutes(id * 60.0 + 5.0),
                        TaskOutcome::Terk);
    attempt.setId(id);
    attempt.addEvent(std::make_unique<FrictionEvent>(kStart.plusMinutes(id * 60.0 + 2.0), DataSource::Otomatik,
                                                     FrictionKind::Hata, 2, 2));
    if (escape) {
        auto event = std::make_unique<WorkaroundEvent>(kStart.plusMinutes(id * 60.0 + 5.0), *escape, tool, minutes);
        event->setId(800 + id);
        attempt.addEvent(std::move(event));
    }
    return attempt;
}

std::vector<TaskAttempt> summaryScenario()
{
    std::vector<TaskAttempt> attempts;
    attempts.push_back(escapeAttempt(1, "stok_guncelleme", "u1", DataSource::CalisanBildirimi, "Excel", 20.0));
    attempts.push_back(escapeAttempt(2, "stok_guncelleme", "u2", DataSource::CalisanBildirimi, "Excel", 30.0));
    attempts.push_back(escapeAttempt(3, "stok_guncelleme", "u3", DataSource::CalisanBildirimi, "Kâğıt form", 25.0));
    attempts.push_back(escapeAttempt(4, "stok_guncelleme", "u1", std::nullopt));                 // "hayır" denmiş
    attempts.push_back(escapeAttempt(5, "stok_guncelleme", "u2", DataSource::SupheliKacis, "bilinmiyor", 25.0));
    attempts.push_back(escapeAttempt(6, "sayim_girisi", "u1", DataSource::CalisanBildirimi, "Excel", 40.0));
    attempts.push_back(escapeAttempt(7, "sayim_girisi", "u1", DataSource::SupheliKacis, "bilinmiyor", 15.0));
    attempts.push_back(escapeAttempt(8, "fatura_kesme", "u3", std::nullopt));                    // soru yok
    return attempts;
}

std::vector<EscapeCheck> summaryAnswers()
{
    const DateTime when(2026, 11, 10);
    return {EscapeCheck(1, EscapeAnswer::Evet, when), EscapeCheck(2, EscapeAnswer::Evet, when),
            EscapeCheck(3, EscapeAnswer::Evet, when), EscapeCheck(4, EscapeAnswer::Hayir, when),
            EscapeCheck(6, EscapeAnswer::Evet, when)};
}

} // namespace

TEST(EscapeCheckServiceTest, SummaryCountsAnswersPerTaskTypeWithoutIdentity)
{
    FakeTaskAttemptRepository attempts{summaryScenario};
    FixedBaselineCalculator baseline{{}};
    FakeEscapeCheckRepository checks(summaryAnswers());
    const EscapeCheckService service(attempts, baseline, checks);

    const auto summary = service.summarize(1);
    ASSERT_EQ(2u, summary.size());   // fatura_kesme'de soru yok: listelenmez
    const EscapeSummary& stock = summary[1];   // iş türü adına göre: sayim_girisi, stok_guncelleme
    EXPECT_EQ("stok_guncelleme", stock.taskType);
    EXPECT_EQ(1, stock.pending);
    EXPECT_EQ(3, stock.confirmed);
    EXPECT_EQ(1, stock.denied);
    EXPECT_FALSE(stock.detailsHidden);
    ASSERT_EQ(2u, stock.tools.size());
    EXPECT_EQ("Excel", stock.tools[0].first);   // çoktan aza
    EXPECT_EQ(2, stock.tools[0].second);
    EXPECT_EQ("Kâğıt form", stock.tools[1].first);
    ASSERT_TRUE(stock.averageMinutes.has_value());
    EXPECT_DOUBLE_EQ(25.0, *stock.averageMinutes);   // (20 + 30 + 25) / 3
}

TEST(EscapeCheckServiceTest, SmallGroupsHideToolAndDuration)
{
    // Küçük grup koruması: sayim_girisi'nde tek "evet" var. Aracı ve süresi gösterilseydi
    // o tek çalışanın cevabı olurdu; sayılar ise görünür kalır.
    FakeTaskAttemptRepository attempts{summaryScenario};
    FixedBaselineCalculator baseline{{}};
    FakeEscapeCheckRepository checks(summaryAnswers());
    const EscapeCheckService service(attempts, baseline, checks);

    // Vektör bir değişkende tutulur: summarize(1)[0]'a referans tutmak, satır sonunda yok olan
    // geçici vektörün içine boşa düşen (dangling) bir referans bırakırdı.
    const auto summary = service.summarize(1);
    const EscapeSummary& counting = summary[0];
    EXPECT_EQ("sayim_girisi", counting.taskType);
    EXPECT_EQ(1, counting.confirmed);
    EXPECT_EQ(1, counting.pending);
    EXPECT_TRUE(counting.detailsHidden);
    EXPECT_TRUE(counting.tools.empty());
    EXPECT_FALSE(counting.averageMinutes.has_value());
}

TEST(EscapeCheckServiceTest, EmployeeSeesOnlyTheirOwnQuestions)
{
    FakeTaskAttemptRepository attempts{summaryScenario};
    FixedBaselineCalculator baseline{{}};
    FakeEscapeCheckRepository checks(summaryAnswers());
    const EscapeCheckService service(attempts, baseline, checks);

    EXPECT_EQ((std::vector<std::string>{"u1", "u2"}), service.usersWithPending({1}, kAssumptions));
    const auto own = service.pendingFor({1}, "u1", kAssumptions);
    ASSERT_EQ(1u, own.size());
    EXPECT_EQ(7, own[0].attemptId);
    EXPECT_TRUE(service.pendingFor({1}, "u3", kAssumptions).empty());   // u3'ün bekleyen sorusu yok
}

TEST(EscapeCheckServiceTest, AnswersAreForwardedWithTheRightAnswer)
{
    FakeTaskAttemptRepository attempts{serviceScenario};
    FixedBaselineCalculator baseline{{}};
    FakeEscapeCheckRepository checks;
    EscapeCheckService service(attempts, baseline, checks);

    service.confirm(6, 506, "Excel", 20.0, DateTime(2026, 11, 4));
    service.deny(1, 501, DateTime(2026, 11, 4));
    ASSERT_EQ(2u, checks.calls().size());
    EXPECT_EQ(EscapeAnswer::Evet, checks.calls()[0].check.answer());
    EXPECT_EQ("Excel", checks.calls()[0].altTool);
    EXPECT_EQ(EscapeAnswer::Hayir, checks.calls()[1].check.answer());
    EXPECT_EQ(501, checks.calls()[1].eventId);
}
