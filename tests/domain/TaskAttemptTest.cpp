#include "domain/TaskAttempt.h"

#include "domain/Assumptions.h"
#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <utility>

using namespace apppulse::domain;

namespace {

// Bölüm 3 senaryosundaki deneme: 09:30'da başlar, 10:00'da Excel'de biter.
TaskAttempt makeStockUpdateAttempt()
{
    return TaskAttempt(1, "stok_guncelleme", "u_7f3a9c",
                       DateTime::parse("2026-11-18T09:30:00"),
                       DateTime::parse("2026-11-18T10:00:00"),
                       TaskOutcome::BaskaYoldaTamamlandi);
}

} // namespace

TEST(TaskAttemptTest, StoresItsData)
{
    const TaskAttempt a = makeStockUpdateAttempt();
    EXPECT_EQ(1, a.moduleId());
    EXPECT_EQ("stok_guncelleme", a.taskType());
    EXPECT_EQ("u_7f3a9c", a.userCode());
    EXPECT_EQ(TaskOutcome::BaskaYoldaTamamlandi, a.outcome());
    EXPECT_FALSE(a.id().has_value());
    EXPECT_TRUE(a.events().empty());
}

TEST(TaskAttemptTest, DurationIsMeasuredFromTimestamps)
{
    const TaskAttempt a = makeStockUpdateAttempt();
    ASSERT_TRUE(a.durationMinutes().has_value());
    EXPECT_DOUBLE_EQ(30.0, *a.durationMinutes());
}

TEST(TaskAttemptTest, DurationIsUnknownWithoutEndTime)
{
    // Terk edilmiş, bitişi bilinmeyen deneme: süre "0" değil, "bilinmiyor".
    const TaskAttempt a(1, "stok_guncelleme", "u_7f3a9c",
                        DateTime::parse("2026-11-18T09:30:00"), std::nullopt,
                        TaskOutcome::Terk);
    EXPECT_FALSE(a.durationMinutes().has_value());
}

TEST(TaskAttemptTest, ZeroDurationIsAllowed)
{
    // Şema: ended_at >= started_at. Eşitlik geçerli.
    const auto t = DateTime::parse("2026-11-18T09:30:00");
    const TaskAttempt a(1, "stok_guncelleme", "u_7f3a9c", t, t, TaskOutcome::Terk);
    EXPECT_DOUBLE_EQ(0.0, *a.durationMinutes());
}

TEST(TaskAttemptTest, RejectsEndBeforeStart)
{
    // Ters zamanlı kayıt veri hatasıdır; deneme hiç oluşmamalı.
    EXPECT_THROW(TaskAttempt(1, "stok_guncelleme", "u_7f3a9c",
                             DateTime::parse("2026-11-18T10:00:00"),
                             DateTime::parse("2026-11-18T09:45:00"),
                             TaskOutcome::SistemdeTamamlandi),
                 DomainError);
}

TEST(TaskAttemptTest, RejectsBlankTextsAndInvalidModule)
{
    const auto t = DateTime::parse("2026-11-18T09:30:00");
    EXPECT_THROW(TaskAttempt(1, "", "u_7f3a9c", t, t, TaskOutcome::Terk), DomainError);
    EXPECT_THROW(TaskAttempt(1, "stok_guncelleme", " ", t, t, TaskOutcome::Terk), DomainError);
    EXPECT_THROW(TaskAttempt(0, "stok_guncelleme", "u_7f3a9c", t, t, TaskOutcome::Terk), DomainError);
}

TEST(TaskAttemptTest, CombinesFrictionAndWorkaroundInOneStory)
{
    // Bölüm 3'ün tamamı: 3 hata + Excel'e kaçış + başka yolda tamamlandı.
    TaskAttempt a = makeStockUpdateAttempt();
    a.addEvent(std::make_unique<FrictionEvent>(
        DateTime::parse("2026-11-18T09:35:00"), DataSource::Otomatik, FrictionKind::Hata, 2, 3));
    a.addEvent(std::make_unique<WorkaroundEvent>(
        DateTime::parse("2026-11-18T09:40:00"), DataSource::CalisanBildirimi, "Excel", 20.0));

    ASSERT_EQ(2u, a.events().size());
    EXPECT_EQ(EventType::Friction, a.events()[0]->type());
    EXPECT_EQ(EventType::Workaround, a.events()[1]->type());
}

TEST(TaskAttemptTest, AddEventTakesOwnership)
{
    TaskAttempt a = makeStockUpdateAttempt();
    auto event = std::make_unique<WorkaroundEvent>(
        DateTime::parse("2026-11-18T09:40:00"), DataSource::CalisanBildirimi, "Excel", 20.0);
    const UsageEvent* raw = event.get();   // adresi not al (sahip olmadan bakmak)

    a.addEvent(std::move(event));

    EXPECT_EQ(nullptr, event);              // taşındıktan sonra bizim elimizde boş
    EXPECT_EQ(raw, a.events()[0].get());    // aynı nesne artık denemenin içinde
}

TEST(TaskAttemptTest, RejectsNullEvent)
{
    TaskAttempt a = makeStockUpdateAttempt();
    EXPECT_THROW(a.addEvent(nullptr), DomainError);
}

TEST(TaskAttemptTest, CanBeMovedButNotCopied)
{
    // Tek sahiplik kuralının derleme zamanı kanıtı:
    static_assert(!std::is_copy_constructible_v<TaskAttempt>,
                  "TaskAttempt kopyalanamamalı: olayların tek sahibi olmalı");
    static_assert(std::is_move_constructible_v<TaskAttempt>,
                  "TaskAttempt taşınabilmeli (örn. vektöre konabilmeli)");

    // Taşıma: olaylar yeni nesneye geçer.
    TaskAttempt original = makeStockUpdateAttempt();
    original.addEvent(std::make_unique<WorkaroundEvent>(
        DateTime::parse("2026-11-18T09:40:00"), DataSource::CalisanBildirimi, "Excel", 20.0));

    const TaskAttempt moved = std::move(original);
    EXPECT_EQ(1u, moved.events().size());
}
