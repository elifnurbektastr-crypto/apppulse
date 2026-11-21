// SimulatorAdapter testleri. Rastgele veri ürettiği için tam değerleri değil
// ÖZELLİKLERİ denetliyoruz: tekrarlanabilirlik, iş günü/saati, oranlar, olay yapısı.
// (C++ standardı dağılım algoritmalarını sabitlemez; aynı tohum farklı derleyicide
// farklı sayılar verebilir. Özellik testleri her derleyicide geçerli kalır.)

#include "infrastructure/SimulatorAdapter.h"

#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

const DateTime kMonday = DateTime(2026, 11, 2);           // Pazartesi
const DateTime kTwoWeeksLater = DateTime(2026, 11, 16);   // 10 iş günü sonrası

std::vector<SimulatedTaskProfile> oneProfile(int attemptsPerDay = 20)
{
    return {{1, "stok_guncelleme", 10.0, attemptsPerDay, {{7, FrictionKind::Hata, 0.3, 0.5, 0.2}}}};
}

SimulationSettings withSeed(unsigned seed)
{
    SimulationSettings settings;
    settings.seed = seed;
    return settings;
}

// Bir denemeyi karşılaştırılabilir kısa bir metne çevirir.
std::string fingerprint(const TaskAttempt& a)
{
    return a.startedAt().toString() + "|" + (a.endedAt() ? a.endedAt()->toString() : "-") + "|"
           + a.userCode() + "|" + std::to_string(a.events().size());
}

} // namespace

TEST(SimulatorAdapterTest, SameSeedProducesSameData)
{
    const SimulatorAdapter first(oneProfile(), withSeed(42));
    const SimulatorAdapter second(oneProfile(), withSeed(42));
    const auto a = first.fetchAttempts(kMonday, kTwoWeeksLater);
    const auto b = second.fetchAttempts(kMonday, kTwoWeeksLater);
    const auto again = first.fetchAttempts(kMonday, kTwoWeeksLater);   // aynı nesne, ikinci çağrı

    ASSERT_EQ(a.size(), b.size());
    ASSERT_EQ(a.size(), again.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        EXPECT_EQ(fingerprint(a[i]), fingerprint(b[i]));
        EXPECT_EQ(fingerprint(a[i]), fingerprint(again[i]));
    }
}

TEST(SimulatorAdapterTest, DifferentSeedProducesDifferentData)
{
    const auto a = SimulatorAdapter(oneProfile(), withSeed(1)).fetchAttempts(kMonday, kTwoWeeksLater);
    const auto b = SimulatorAdapter(oneProfile(), withSeed(2)).fetchAttempts(kMonday, kTwoWeeksLater);
    ASSERT_EQ(a.size(), b.size());   // miktar profilden gelir, aynı
    int differences = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        differences += fingerprint(a[i]) != fingerprint(b[i]) ? 1 : 0;
    }
    EXPECT_GT(differences, 0);
}

TEST(SimulatorAdapterTest, OnlyWorkdaysAndWithinWorkingHours)
{
    const SimulatorAdapter simulator(oneProfile());
    const auto attempts = simulator.fetchAttempts(kMonday, kTwoWeeksLater);

    EXPECT_EQ(10u * 20u, attempts.size());   // 10 iş günü × 20 deneme (hafta sonu yok)
    const SimulationSettings defaults;
    for (const TaskAttempt& attempt : attempts) {
        EXPECT_LE(attempt.startedAt().isoWeekday(), 5) << attempt.startedAt().toString();
        EXPECT_GE(attempt.startedAt().minuteOfDay(), defaults.workdayStartMinute);
        EXPECT_LT(attempt.startedAt().minuteOfDay(), defaults.workdayEndMinute);
    }
}

TEST(SimulatorAdapterTest, AttemptsAreSortedAndUnsaved)
{
    const auto attempts = SimulatorAdapter(oneProfile()).fetchAttempts(kMonday, kTwoWeeksLater);
    for (std::size_t i = 1; i < attempts.size(); ++i) {
        EXPECT_LE(attempts[i - 1].startedAt(), attempts[i].startedAt());
    }
    EXPECT_FALSE(attempts.front().id().has_value());   // kaydetmek çağıranın işi
}

TEST(SimulatorAdapterTest, FrictionRateIsCloseToConfigured)
{
    // 1000 deneme, sürtünme olasılığı 0,3 -> beklenen ~300. İstatistiksel pay ±0,05
    // (standart sapmanın ~3 katı): Testin şans eseri kırılma ihtimali çok düşük.
    const auto attempts = SimulatorAdapter(oneProfile(100)).fetchAttempts(kMonday, kTwoWeeksLater);
    ASSERT_EQ(1000u, attempts.size());

    int withFriction = 0;
    for (const TaskAttempt& attempt : attempts) {
        withFriction += attempt.events().empty() ? 0 : 1;
    }
    const double rate = withFriction / 1000.0;
    EXPECT_NEAR(0.3, rate, 0.05);
}

TEST(SimulatorAdapterTest, EventStructureFollowsTheScenarioRules)
{
    // Kurallar: sürtünme her zaman önce; kaçış varsa ikinci olay ve AYNI soruna
    // bağlı; kaçışlı deneme "başka yolda tamamlandı"; sürtünmelerin ~%80'i bağlı.
    const auto attempts = SimulatorAdapter(oneProfile(100)).fetchAttempts(kMonday, kTwoWeeksLater);

    int frictions = 0;
    int classified = 0;
    int escapes = 0;
    for (const TaskAttempt& attempt : attempts) {
        const auto& events = attempt.events();
        if (events.empty()) {
            continue;
        }
        ASSERT_EQ(EventType::Friction, events[0]->type());
        ++frictions;
        classified += events[0]->issueId().has_value() ? 1 : 0;
        if (events.size() == 2) {
            ++escapes;
            EXPECT_EQ(EventType::Workaround, events[1]->type());
            EXPECT_EQ(events[0]->issueId(), events[1]->issueId());
            EXPECT_EQ(DataSource::CalisanBildirimi, events[1]->source());
            EXPECT_EQ(TaskOutcome::BaskaYoldaTamamlandi, attempt.outcome());
        }
    }
    ASSERT_GT(frictions, 0);
    EXPECT_NEAR(0.8, static_cast<double>(classified) / frictions, 0.08);
    EXPECT_NEAR(0.5, static_cast<double>(escapes) / frictions, 0.1);   // kaçış olasılığı 0,5
}

TEST(SimulatorAdapterTest, IsLabeledAsSimulatedAndUsableThroughTheInterface)
{
    const SimulatorAdapter simulator(oneProfile());
    const IEventSourceAdapter& source = simulator;   // Adapter: kaynağın türünü bilmeden kullanım
    EXPECT_TRUE(source.isSimulated());
    EXPECT_EQ("ERP Simülatörü", source.sourceName());
    EXPECT_FALSE(source.fetchAttempts(kMonday, kTwoWeeksLater).empty());
}

TEST(SimulatorAdapterTest, InvalidSettingsAndRangesAreRejected)
{
    auto badProbability = oneProfile();
    badProbability[0].issues[0].frictionProbability = 1.5;
    EXPECT_THROW(SimulatorAdapter{badProbability}, DomainError);

    auto badDuration = oneProfile();
    badDuration[0].typicalMinutes = 0.0;
    EXPECT_THROW(SimulatorAdapter{badDuration}, DomainError);

    SimulationSettings badHours;
    badHours.workdayStartMinute = 18 * 60;   // bitişten sonra
    EXPECT_THROW(SimulatorAdapter(oneProfile(), badHours), DomainError);

    const SimulatorAdapter simulator(oneProfile());
    EXPECT_THROW(simulator.fetchAttempts(kTwoWeeksLater, kMonday), DomainError);              // ters aralık
    EXPECT_THROW(simulator.fetchAttempts(kMonday.plusMinutes(60), kTwoWeeksLater), DomainError);   // gece yarısı değil
}
