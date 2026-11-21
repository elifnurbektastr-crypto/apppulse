// FrictionEvent ve WorkaroundEvent testleri. İkisi tek dosyada, çünkü asıl
// göstermek istediğimiz şey ortak taban sınıf üzerinden POLİMORFİK davranış.

#include "domain/Assumptions.h"
#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <vector>

using namespace apppulse::domain;

namespace {
const DateTime kTime = DateTime::parse("2026-11-18T09:35:00");
} // namespace

// --- FrictionEvent ----------------------------------------------------------------

TEST(FrictionEventTest, StoresItsData)
{
    const FrictionEvent e(kTime, DataSource::Otomatik, FrictionKind::Hata, 2, 3);
    EXPECT_EQ(EventType::Friction, e.type());
    EXPECT_EQ(kTime, e.occurredAt());
    EXPECT_EQ(DataSource::Otomatik, e.source());
    EXPECT_EQ(FrictionKind::Hata, e.kind());
    EXPECT_EQ(2, e.severity());
    EXPECT_EQ(3, e.retryCount());
    EXPECT_FALSE(e.id().has_value());        // henüz kaydedilmedi
    EXPECT_FALSE(e.issueId().has_value());   // henüz sınıflandırılmadı
}

TEST(FrictionEventTest, EstimateIsRetryCountTimesMinutesPerRetry)
{
    // Bölüm 3 senaryosu: 3 kez hata -> 3 × 5 dk = 15 dk (yedek tahmin)
    const Assumptions assumptions(300.0);
    const FrictionEvent e(kTime, DataSource::Otomatik, FrictionKind::Hata, 2, 3);
    EXPECT_DOUBLE_EQ(15.0, e.estimatedLostMinutes(assumptions));
}

TEST(FrictionEventTest, EstimateFollowsTheAssumption)
{
    // Varsayım değişince tahmin de değişmeli: rakam koda gömülü değil.
    Assumptions assumptions(300.0);
    assumptions.setMinutesPerRetry(2.0);
    const FrictionEvent e(kTime, DataSource::Otomatik, FrictionKind::Tekrar, std::nullopt, 4);
    EXPECT_DOUBLE_EQ(8.0, e.estimatedLostMinutes(assumptions));
}

TEST(FrictionEventTest, UnknownRetryCountEstimatesZero)
{
    // Tekrar sayısı bilinmiyorsa uydurma değer eklemiyoruz.
    const Assumptions assumptions(300.0);
    const FrictionEvent e(kTime, DataSource::Otomatik, FrictionKind::Yavaslik);
    EXPECT_FALSE(e.retryCount().has_value());
    EXPECT_DOUBLE_EQ(0.0, e.estimatedLostMinutes(assumptions));
}

TEST(FrictionEventTest, RejectsInvalidSeverityAndRetryCount)
{
    // Şema: severity BETWEEN 1 AND 3, retry_count >= 0
    EXPECT_THROW(FrictionEvent(kTime, DataSource::Otomatik, FrictionKind::Hata, 0), DomainError);
    EXPECT_THROW(FrictionEvent(kTime, DataSource::Otomatik, FrictionKind::Hata, 4), DomainError);
    EXPECT_THROW(FrictionEvent(kTime, DataSource::Otomatik, FrictionKind::Hata, 1, -1), DomainError);
    EXPECT_NO_THROW(FrictionEvent(kTime, DataSource::Otomatik, FrictionKind::Hata, 1, 0));
}

// --- WorkaroundEvent ------------------------------------------------------------

TEST(WorkaroundEventTest, StoresItsData)
{
    const WorkaroundEvent e(kTime, DataSource::CalisanBildirimi, "Excel", 20.0);
    EXPECT_EQ(EventType::Workaround, e.type());
    EXPECT_EQ(DataSource::CalisanBildirimi, e.source());
    EXPECT_EQ("Excel", e.altTool());
    EXPECT_DOUBLE_EQ(20.0, e.minutesSpent());
}

TEST(WorkaroundEventTest, EstimateIsMinutesSpent)
{
    const Assumptions assumptions(300.0);
    const WorkaroundEvent e(kTime, DataSource::CalisanBildirimi, "Excel", 20.0);
    EXPECT_DOUBLE_EQ(20.0, e.estimatedLostMinutes(assumptions));
}

TEST(WorkaroundEventTest, RejectsBlankToolAndNegativeMinutes)
{
    EXPECT_THROW(WorkaroundEvent(kTime, DataSource::CalisanBildirimi, "", 20.0), DomainError);
    EXPECT_THROW(WorkaroundEvent(kTime, DataSource::CalisanBildirimi, "  ", 20.0), DomainError);
    EXPECT_THROW(WorkaroundEvent(kTime, DataSource::CalisanBildirimi, "Excel", -1.0), DomainError);
}

// --- Ortak taban sınıf davranışı -------------------------------------------------

TEST(UsageEventTest, IssueCanBeAssignedAndCleared)
{
    WorkaroundEvent e(kTime, DataSource::CalisanBildirimi, "Excel", 20.0);
    e.setIssueId(7);
    EXPECT_EQ(7, e.issueId());

    e.setIssueId(std::nullopt);   // sorundan ayır -> "sınıflandırılmamış"
    EXPECT_FALSE(e.issueId().has_value());

    EXPECT_THROW(e.setIssueId(0), DomainError);
    EXPECT_THROW(e.setId(-5), DomainError);
}

TEST(UsageEventTest, PolymorphismThroughBasePointer)
{
    // HOCAYA GÖSTERİLECEK TEST: Liste yalnızca "UsageEvent" işaretçisi tutar.
    // Kod, hangisinin Friction hangisinin Workaround olduğunu bilmeden
    // estimatedLostMinutes() çağırır; her nesne KENDİ formülünü uygular.
    const Assumptions assumptions(300.0);

    std::vector<std::unique_ptr<UsageEvent>> events;
    events.push_back(std::make_unique<FrictionEvent>(
        kTime, DataSource::Otomatik, FrictionKind::Hata, 2, 3));
    events.push_back(std::make_unique<WorkaroundEvent>(
        kTime, DataSource::CalisanBildirimi, "Excel", 20.0));

    std::vector<double> estimates;
    for (const auto& event : events) {
        estimates.push_back(event->estimatedLostMinutes(assumptions));   // sanal çağrı
    }

    EXPECT_DOUBLE_EQ(15.0, estimates[0]);   // FrictionEvent: 3 × 5
    EXPECT_DOUBLE_EQ(20.0, estimates[1]);   // WorkaroundEvent: 20
    EXPECT_EQ(EventType::Friction, events[0]->type());
    EXPECT_EQ(EventType::Workaround, events[1]->type());
}

TEST(UsageEventTest, DesignRulesAreEnforcedByTheCompiler)
{
    // static_assert: Derleme zamanında kontrol edilir. Bu kurallar bozulursa
    // test çalışmadan önce derleme başarısız olur.
    static_assert(std::is_abstract_v<UsageEvent>,
                  "UsageEvent soyut olmalı: türü belirsiz olay oluşturulamamalı");
    static_assert(std::has_virtual_destructor_v<UsageEvent>,
                  "Taban işaretçi üzerinden silme için sanal yıkıcı şart");
    static_assert(!std::is_copy_constructible_v<FrictionEvent>,
                  "Olaylar kopyalanamamalı (dilimleme riski)");
    static_assert(std::is_base_of_v<UsageEvent, WorkaroundEvent>);
    SUCCEED();
}
