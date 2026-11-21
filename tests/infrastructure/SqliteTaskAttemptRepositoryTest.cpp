#include "infrastructure/SqliteTaskAttemptRepository.h"

#include "domain/Assumptions.h"
#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"
#include "infrastructure/DatabaseError.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;
using apppulse::testing::createSchemaDatabase;
using apppulse::testing::queryInt;

namespace {

DateTime at(const char* text) { return DateTime::parse(text); }

// Bölüm 3 senaryosu: 3 hata, Excel'e kaçış, başka yolda tamamlandı.
TaskAttempt makeScenarioAttempt(std::int64_t moduleId = 1, const char* start = "2026-11-18T09:30:00",
                                const char* end = "2026-11-18T10:00:00")
{
    TaskAttempt attempt(moduleId, "stok_guncelleme", "u_7f3a9c", at(start), at(end),
                        TaskOutcome::BaskaYoldaTamamlandi);

    auto friction = std::make_unique<FrictionEvent>(
        at("2026-11-18T09:35:00"), DataSource::Otomatik, FrictionKind::Hata, 2, 3);
    friction->setIssueId(1);
    attempt.addEvent(std::move(friction));

    attempt.addEvent(std::make_unique<WorkaroundEvent>(
        at("2026-11-18T09:40:00"), DataSource::CalisanBildirimi, "Excel", 20.0));
    return attempt;
}

} // namespace

// Her test: gerçek şema + temel kayıtlar (kurum, uygulama, iki modül, bir sorun).
// Organization/Application/Module sınıfları sonraki adımda; şimdilik doğrudan SQL.
class SqliteTaskAttemptRepositoryTest : public ::testing::Test {
protected:
    SqliteTaskAttemptRepositoryTest()
        : db_(createSchemaDatabase())
        , repository_(db_)
    {
        db_.execute(
            "INSERT INTO organization (id, name) VALUES (1, 'Demo A.Ş.');"
            "INSERT INTO application (id, organization_id, name) VALUES (1, 1, 'ERP');"
            "INSERT INTO module (id, application_id, name) VALUES (1, 1, 'Stok'), (2, 1, 'Satış');"
            "INSERT INTO issue (id, module_id, title, category) VALUES (1, 1, 'Zaman aşımı', 'performans');");
    }

    // Üye sırası önemli: repository_ db_'ye referans tutar, bu yüzden db_ ÖNCE
    // oluşturulmalı. C++ üyeleri sınıftaki bildirim sırasıyla oluşturur.
    SqliteDatabase db_;
    SqliteTaskAttemptRepository repository_;
};

// --- Kaydetme ----------------------------------------------------------------------

TEST_F(SqliteTaskAttemptRepositoryTest, SaveAssignsIdsToAttemptAndEvents)
{
    TaskAttempt attempt = makeScenarioAttempt();
    repository_.save(attempt);

    ASSERT_TRUE(attempt.id().has_value());
    for (const auto& event : attempt.events()) {
        EXPECT_TRUE(event->id().has_value());
    }
    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM task_attempt"));
    EXPECT_EQ(2, queryInt(db_, "SELECT COUNT(*) FROM usage_event"));
}

TEST_F(SqliteTaskAttemptRepositoryTest, SavingTwiceIsRejected)
{
    TaskAttempt attempt = makeScenarioAttempt();
    repository_.save(attempt);
    EXPECT_THROW(repository_.save(attempt), DomainError);
    EXPECT_EQ(1, queryInt(db_, "SELECT COUNT(*) FROM task_attempt"));
}

TEST_F(SqliteTaskAttemptRepositoryTest, FailedSaveRollsBackEverything)
{
    // Deneme satırı başarıyla eklenir, ama ikinci olay var olmayan bir soruna
    // (issue 999) bağlı: yabancı anahtar ihlali. Transaction sayesinde deneme
    // satırı da geri alınmalı ve nesnelere id YAZILMAMALI.
    TaskAttempt attempt = makeScenarioAttempt();
    attempt.events()[1]->setIssueId(999);

    EXPECT_THROW(repository_.save(attempt), DatabaseError);

    EXPECT_EQ(0, queryInt(db_, "SELECT COUNT(*) FROM task_attempt"));
    EXPECT_EQ(0, queryInt(db_, "SELECT COUNT(*) FROM usage_event"));
    EXPECT_FALSE(attempt.id().has_value());
    EXPECT_FALSE(attempt.events()[0]->id().has_value());
}

// --- Gidiş-dönüş: kaydedilen her şey aynen geri okunmalı ------------------------

TEST_F(SqliteTaskAttemptRepositoryTest, RoundTripPreservesAllFields)
{
    TaskAttempt original = makeScenarioAttempt();
    repository_.save(original);

    const std::optional<TaskAttempt> loaded = repository_.findById(*original.id());
    ASSERT_TRUE(loaded.has_value());

    EXPECT_EQ(original.id(), loaded->id());
    EXPECT_EQ(1, loaded->moduleId());
    EXPECT_EQ("stok_guncelleme", loaded->taskType());
    EXPECT_EQ("u_7f3a9c", loaded->userCode());
    EXPECT_EQ(at("2026-11-18T09:30:00"), loaded->startedAt());
    EXPECT_EQ(at("2026-11-18T10:00:00"), loaded->endedAt());
    EXPECT_EQ(TaskOutcome::BaskaYoldaTamamlandi, loaded->outcome());
    ASSERT_EQ(2u, loaded->events().size());

    // Testte dynamic_cast kullanmak serbest: Doğru alt sınıfın üretildiğini
    // doğrulamak istiyoruz. (Başarısız olursa nullptr döner.)
    const auto* friction = dynamic_cast<const FrictionEvent*>(loaded->events()[0].get());
    ASSERT_NE(nullptr, friction);
    EXPECT_EQ(FrictionKind::Hata, friction->kind());
    EXPECT_EQ(2, friction->severity());
    EXPECT_EQ(3, friction->retryCount());
    EXPECT_EQ(DataSource::Otomatik, friction->source());
    EXPECT_EQ(1, friction->issueId());
    EXPECT_EQ(original.events()[0]->id(), friction->id());

    const auto* workaround = dynamic_cast<const WorkaroundEvent*>(loaded->events()[1].get());
    ASSERT_NE(nullptr, workaround);
    EXPECT_EQ("Excel", workaround->altTool());
    EXPECT_DOUBLE_EQ(20.0, workaround->minutesSpent());
    EXPECT_EQ(DataSource::CalisanBildirimi, workaround->source());
    EXPECT_FALSE(workaround->issueId().has_value());   // sınıflandırılmamış
}

TEST_F(SqliteTaskAttemptRepositoryTest, RoundTripPreservesMissingValues)
{
    // Boş (NULL) alanlar boş olarak geri gelmeli; 0 ya da "" olarak DEĞİL.
    TaskAttempt attempt(1, "stok_guncelleme", "u1", at("2026-11-18T09:30:00"), std::nullopt,
                        TaskOutcome::Terk);
    attempt.addEvent(std::make_unique<FrictionEvent>(
        at("2026-11-18T09:31:00"), DataSource::Otomatik, FrictionKind::Terk));   // severity/retry yok
    repository_.save(attempt);

    const auto loaded = repository_.findById(*attempt.id());
    ASSERT_TRUE(loaded.has_value());
    EXPECT_FALSE(loaded->endedAt().has_value());
    EXPECT_FALSE(loaded->durationMinutes().has_value());

    const auto* friction = dynamic_cast<const FrictionEvent*>(loaded->events()[0].get());
    ASSERT_NE(nullptr, friction);
    EXPECT_FALSE(friction->severity().has_value());
    EXPECT_FALSE(friction->retryCount().has_value());
}

TEST_F(SqliteTaskAttemptRepositoryTest, PolymorphismSurvivesTheDatabase)
{
    // Veritabanından okunan olaylar taban sınıf işaretçisi üzerinden yine
    // kendi formüllerini uygulamalı: 3 × 5 = 15 ve 20 dakika.
    TaskAttempt attempt = makeScenarioAttempt();
    repository_.save(attempt);
    const auto loaded = repository_.findById(*attempt.id());
    ASSERT_TRUE(loaded.has_value());

    const Assumptions assumptions(300.0);
    EXPECT_DOUBLE_EQ(15.0, loaded->events()[0]->estimatedLostMinutes(assumptions));
    EXPECT_DOUBLE_EQ(20.0, loaded->events()[1]->estimatedLostMinutes(assumptions));
}

// --- Sorgular ------------------------------------------------------------------------

TEST_F(SqliteTaskAttemptRepositoryTest, FindByIdReturnsEmptyWhenMissing)
{
    EXPECT_FALSE(repository_.findById(12345).has_value());
}

TEST_F(SqliteTaskAttemptRepositoryTest, FindByModuleFiltersSortsAndKeepsEventsWithTheirAttempt)
{
    // Kasıtlı olarak zaman sırasına UYMADAN kaydediyoruz.
    TaskAttempt later = makeScenarioAttempt(1, "2026-11-18T14:00:00", "2026-11-18T14:20:00");
    TaskAttempt earlier(1, "stok_guncelleme", "u2", at("2026-11-18T08:00:00"),
                        at("2026-11-18T08:10:00"), TaskOutcome::SistemdeTamamlandi);   // olaysız
    TaskAttempt otherModule = makeScenarioAttempt(2);
    repository_.save(later);
    repository_.save(earlier);
    repository_.save(otherModule);

    const std::vector<TaskAttempt> found = repository_.findByModule(1);

    ASSERT_EQ(2u, found.size());                         // modül 2'deki gelmedi
    EXPECT_EQ(earlier.id(), found[0].id());              // başlangıca göre sıralı
    EXPECT_EQ(later.id(), found[1].id());
    EXPECT_TRUE(found[0].events().empty());              // olaylar yanlış denemeye gitmedi
    EXPECT_EQ(2u, found[1].events().size());
}

TEST_F(SqliteTaskAttemptRepositoryTest, FindByModuleWithNoAttemptsIsEmpty)
{
    EXPECT_TRUE(repository_.findByModule(2).empty());
}

// --- Bağımlılığı tersine çevirme ---------------------------------------------------

TEST_F(SqliteTaskAttemptRepositoryTest, WorksThroughTheDomainInterface)
{
    // Üst katmanlar (AnalyticsService) yalnızca bu arayüzü görecek.
    // Bu fonksiyon SQLite'tan habersiz yazılmış olsa bile aynı şekilde çalışır.
    static_assert(std::is_base_of_v<ITaskAttemptRepository, SqliteTaskAttemptRepository>);

    ITaskAttemptRepository& repository = repository_;
    TaskAttempt attempt = makeScenarioAttempt();
    repository.save(attempt);
    EXPECT_EQ(1u, repository.findByModule(1).size());
}
