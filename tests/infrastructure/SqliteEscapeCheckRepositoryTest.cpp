#include "infrastructure/SqliteEscapeCheckRepository.h"

#include "application/AnalyticsService.h"
#include "application/EscapeCheckService.h"
#include "application/TimeBasedCostCalculator.h"
#include "domain/DomainError.h"
#include "support/FakeRepositories.h"
#include "domain/EscapeCheck.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <memory>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;

namespace {

const WorkaroundEvent* findWorkaround(const TaskAttempt& attempt)
{
    for (const auto& event : attempt.events()) {
        if (event->type() == EventType::Workaround) {
            return static_cast<const WorkaroundEvent*>(event.get());
        }
    }
    return nullptr;
}

} // namespace

// Kurulum: bir modül, hata + terk ile biten bir deneme; tespit edilmiş gibi şüpheli kaçış eklenir.
class SqliteEscapeCheckRepositoryTest : public ::testing::Test {
protected:
    SqliteEscapeCheckRepositoryTest()
        : db_(createSchemaDatabase())
        , attempts_(db_)
        , checks_(db_)
    {
        SqliteStructureRepository structure(db_);
        Organization organization("Demo A.Ş.");
        structure.save(organization);
        Application erp(*organization.id(), "ERP");
        structure.save(erp);
        Module stock(*erp.id(), "Stok");
        structure.save(stock);
        moduleId_ = *stock.id();

        TaskAttempt attempt(moduleId_, "stok_guncelleme", "u1", DateTime(2026, 11, 2, 9, 0, 0),
                            DateTime(2026, 11, 2, 9, 30, 0), TaskOutcome::Terk);
        attempt.addEvent(std::make_unique<FrictionEvent>(DateTime(2026, 11, 2, 9, 5, 0), DataSource::Otomatik,
                                                         FrictionKind::Hata, 2, 3));
        attempts_.save(attempt);
        attemptId_ = *attempt.id();
        frictionEventId_ = *attempt.events().front()->id();

        WorkaroundEvent suspected(DateTime(2026, 11, 2, 9, 30, 0), DataSource::SupheliKacis, "bilinmiyor", 15.0);
        attempts_.addEvent(attemptId_, suspected);
        suspectedEventId_ = *suspected.id();
    }

    SqliteDatabase db_;
    SqliteTaskAttemptRepository attempts_;
    SqliteEscapeCheckRepository checks_;
    std::int64_t moduleId_ = 0;
    std::int64_t attemptId_ = 0;
    std::int64_t frictionEventId_ = 0;
    std::int64_t suspectedEventId_ = 0;
};

TEST_F(SqliteEscapeCheckRepositoryTest, AddEventAppendsToAnExistingAttempt)
{
    const auto loaded = attempts_.findById(attemptId_);
    ASSERT_TRUE(loaded.has_value());
    ASSERT_EQ(2u, loaded->events().size());
    const WorkaroundEvent* workaround = findWorkaround(*loaded);
    ASSERT_NE(nullptr, workaround);
    EXPECT_EQ(DataSource::SupheliKacis, workaround->source());
    EXPECT_DOUBLE_EQ(15.0, workaround->minutesSpent());
}

TEST_F(SqliteEscapeCheckRepositoryTest, AddEventRejectsMissingAttemptAndSavedEvent)
{
    WorkaroundEvent orphan(DateTime(2026, 11, 2), DataSource::SupheliKacis, "bilinmiyor", 15.0);
    EXPECT_THROW(attempts_.addEvent(9999, orphan), DomainError);

    WorkaroundEvent twice(DateTime(2026, 11, 2), DataSource::SupheliKacis, "bilinmiyor", 15.0);
    attempts_.addEvent(attemptId_, twice);
    EXPECT_THROW(attempts_.addEvent(attemptId_, twice), DomainError);   // id zaten dolu
}

TEST_F(SqliteEscapeCheckRepositoryTest, ConfirmTurnsTheSuspicionIntoAnEmployeeReport)
{
    checks_.confirm(EscapeCheck(attemptId_, EscapeAnswer::Evet, DateTime(2026, 11, 3, 10, 0, 0)),
                    suspectedEventId_, "Excel", 25.0);

    // Deneme bir değişkende tutulur: Geçici nesnenin içine işaretçi tutmak, satır sonunda
    // nesne yok olunca boşa düşen (dangling) bir işaretçi bırakırdı.
    const auto loaded = attempts_.findById(attemptId_);
    const WorkaroundEvent* workaround = findWorkaround(*loaded);
    ASSERT_NE(nullptr, workaround);
    EXPECT_EQ(DataSource::CalisanBildirimi, workaround->source());
    EXPECT_EQ("Excel", workaround->altTool());
    EXPECT_DOUBLE_EQ(25.0, workaround->minutesSpent());

    const auto checks = checks_.findByModule(moduleId_);
    ASSERT_EQ(1u, checks.size());
    EXPECT_EQ(attemptId_, checks[0].attemptId());
    EXPECT_EQ(EscapeAnswer::Evet, checks[0].answer());
    EXPECT_EQ(DateTime(2026, 11, 3, 10, 0, 0), checks[0].answeredAt());
}

TEST_F(SqliteEscapeCheckRepositoryTest, DenyRemovesOnlyTheSuspicion)
{
    checks_.deny(EscapeCheck(attemptId_, EscapeAnswer::Hayir, DateTime(2026, 11, 3)), suspectedEventId_);

    const auto loaded = attempts_.findById(attemptId_);
    ASSERT_EQ(1u, loaded->events().size());   // ölçülen hata olayı kalır
    EXPECT_EQ(EventType::Friction, loaded->events().front()->type());
    EXPECT_EQ(EscapeAnswer::Hayir, checks_.findByModule(moduleId_).at(0).answer());
}

TEST_F(SqliteEscapeCheckRepositoryTest, AnAttemptIsAnsweredOnlyOnce)
{
    checks_.deny(EscapeCheck(attemptId_, EscapeAnswer::Hayir, DateTime(2026, 11, 3)), suspectedEventId_);
    EXPECT_THROW(checks_.confirm(EscapeCheck(attemptId_, EscapeAnswer::Evet, DateTime(2026, 11, 4)),
                                 suspectedEventId_, "Excel", 10.0),
                 DomainError);
}

TEST_F(SqliteEscapeCheckRepositoryTest, MeasuredEventsCannotBeTouched)
{
    // Yanlış id (ölçülmüş hata olayı) verilirse hiçbir şey değişmez: cevap da yazılmaz (geri alma).
    EXPECT_THROW(checks_.deny(EscapeCheck(attemptId_, EscapeAnswer::Hayir, DateTime(2026, 11, 3)), frictionEventId_),
                 DomainError);
    EXPECT_EQ(2u, attempts_.findById(attemptId_)->events().size());
    EXPECT_TRUE(checks_.findByModule(moduleId_).empty());
}

TEST_F(SqliteEscapeCheckRepositoryTest, AnswerMustMatchTheOperationAndDetailsMustBeValid)
{
    EXPECT_THROW(checks_.confirm(EscapeCheck(attemptId_, EscapeAnswer::Hayir, DateTime(2026, 11, 3)),
                                 suspectedEventId_, "Excel", 10.0),
                 DomainError);
    EXPECT_THROW(checks_.confirm(EscapeCheck(attemptId_, EscapeAnswer::Evet, DateTime(2026, 11, 3)),
                                 suspectedEventId_, "", 10.0),
                 DomainError);
    EXPECT_THROW(checks_.confirm(EscapeCheck(attemptId_, EscapeAnswer::Evet, DateTime(2026, 11, 3)),
                                 suspectedEventId_, "Excel", -1.0),
                 DomainError);
    EXPECT_TRUE(checks_.findByModule(moduleId_).empty());
}

// Uçtan uca (gerçek SQLite + EscapeCheckService + AnalyticsService): Terk edilen,
// cevaplanmamış bir deneme tespit edilir; şüphe kaybı 15 × 0,3 ile ÜSTÜNE ekler;
// "Hayır" denince kalkar ve aynı deneme bir daha işaretlenmez.
TEST(EscapeCheckFlowTest, DetectAnswerAndRecalculate)
{
    using namespace apppulse::application;
    SqliteDatabase db = createSchemaDatabase();
    SqliteStructureRepository structure(db);
    Organization organization("Demo A.Ş.");
    structure.save(organization);
    Application erp(*organization.id(), "ERP");
    structure.save(erp);
    Module stock(*erp.id(), "Stok");
    structure.save(stock);

    SqliteTaskAttemptRepository attempts(db);
    TaskAttempt abandoned(*stock.id(), "stok_guncelleme", "u1", DateTime(2026, 11, 2, 9, 0, 0),
                          DateTime(2026, 11, 2, 9, 5, 0), TaskOutcome::Terk);   // 5 dk: yavaş değil
    abandoned.addEvent(std::make_unique<FrictionEvent>(DateTime(2026, 11, 2, 9, 2, 0), DataSource::Otomatik,
                                                       FrictionKind::Hata, 2, 3));
    attempts.save(abandoned);

    SqliteEscapeCheckRepository checks(db);
    const apppulse::testing::FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    EscapeCheckService service(attempts, baseline, checks);
    const Assumptions assumptions(300.0);
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    const DateTime from(2026, 11, 1);
    const DateTime to(2026, 12, 1);

    EXPECT_DOUBLE_EQ(0.0, analytics.analyzeModule(*stock.id(), from, to, assumptions).total.weightedCostTl);

    EXPECT_EQ(1, service.detect(*stock.id(), assumptions));
    EXPECT_EQ(0, service.detect(*stock.id(), assumptions));   // tekrar çağrı güvenli
    const auto pending = service.pending(*stock.id(), assumptions);
    ASSERT_EQ(1u, pending.size());
    EXPECT_DOUBLE_EQ(kDefaultEscapeMinutes, pending[0].estimatedMinutes);   // teyitli örnek yok

    // 15 dk × 300 TL/saat × 0,3 = 22,5 TL (sınıflandırılmamış: hatanın sorunu yok).
    const auto withSuspicion = analytics.analyzeModule(*stock.id(), from, to, assumptions);
    EXPECT_DOUBLE_EQ(22.5, withSuspicion.total.weightedCostTl);
    EXPECT_DOUBLE_EQ(15.0, withSuspicion.total.estimatedMinutes);

    service.deny(pending[0].attemptId, pending[0].suspectedEventId, DateTime(2026, 11, 3));
    EXPECT_TRUE(service.pending(*stock.id(), assumptions).empty());
    EXPECT_EQ(0, service.detect(*stock.id(), assumptions));   // "hayır" denmiş deneme tekrar sorulmaz
    EXPECT_DOUBLE_EQ(0.0, analytics.analyzeModule(*stock.id(), from, to, assumptions).total.weightedCostTl);
}

TEST(EscapeCheckFlowTest, ConfirmationRaisesTheWeight)
{
    using namespace apppulse::application;
    SqliteDatabase db = createSchemaDatabase();
    SqliteStructureRepository structure(db);
    Organization organization("Demo A.Ş.");
    structure.save(organization);
    Application erp(*organization.id(), "ERP");
    structure.save(erp);
    Module stock(*erp.id(), "Stok");
    structure.save(stock);
    SqliteTaskAttemptRepository attempts(db);
    TaskAttempt abandoned(*stock.id(), "stok_guncelleme", "u1", DateTime(2026, 11, 2, 9, 0, 0),
                          DateTime(2026, 11, 2, 9, 5, 0), TaskOutcome::Terk);
    abandoned.addEvent(std::make_unique<FrictionEvent>(DateTime(2026, 11, 2, 9, 2, 0), DataSource::Otomatik,
                                                       FrictionKind::Hata, 2, 3));
    attempts.save(abandoned);
    SqliteEscapeCheckRepository checks(db);
    const apppulse::testing::FixedBaselineCalculator baseline{{{"stok_guncelleme", 12.0}}};
    EscapeCheckService service(attempts, baseline, checks);
    const Assumptions assumptions(300.0);
    service.detect(*stock.id(), assumptions);
    const auto pending = service.pending(*stock.id(), assumptions);
    ASSERT_EQ(1u, pending.size());

    service.confirm(pending[0].attemptId, pending[0].suspectedEventId, "Excel", 20.0, DateTime(2026, 11, 3));

    // 20 dk × 300 TL/saat × 0,6 (çalışan bildirimi) = 60 TL.
    const TimeBasedCostCalculator cost;
    const AnalyticsService analytics(attempts, baseline, cost);
    EXPECT_DOUBLE_EQ(60.0, analytics.analyzeModule(*stock.id(), DateTime(2026, 11, 1), DateTime(2026, 12, 1),
                                                   assumptions).total.weightedCostTl);
    EXPECT_TRUE(service.pending(*stock.id(), assumptions).empty());
}

TEST(EscapeCheckTest, RequiresAPositiveAttemptId)
{
    EXPECT_THROW(EscapeCheck(0, EscapeAnswer::Evet, DateTime(2026, 11, 3)), DomainError);
    const EscapeCheck check(5, EscapeAnswer::Hayir, DateTime(2026, 11, 3));
    EXPECT_EQ(5, check.attemptId());
    EXPECT_EQ(EscapeAnswer::Hayir, check.answer());
}
