#include "domain/DateTime.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

#include <stdexcept>

using namespace apppulse::domain;

// --- Okuma ve yazma --------------------------------------------------------------

TEST(DateTimeTest, ParseAndToStringRoundTrip)
{
    EXPECT_EQ("2026-11-18T09:30:00", DateTime::parse("2026-11-18T09:30:00").toString());
    EXPECT_EQ("1999-12-31T23:59:59", DateTime::parse("1999-12-31T23:59:59").toString());
}

TEST(DateTimeTest, ParseAcceptsSpaceSeparatorFromSqlite)
{
    // SQLite'ın datetime() fonksiyonu 'T' yerine boşluk kullanır.
    // Çıktımız her zaman 'T' ile standart biçimdedir.
    EXPECT_EQ("2026-11-18T09:30:00", DateTime::parse("2026-11-18 09:30:00").toString());
}

TEST(DateTimeTest, PartsConstructorMatchesParse)
{
    EXPECT_EQ(DateTime(2026, 11, 18, 9, 30, 0), DateTime::parse("2026-11-18T09:30:00"));
    EXPECT_EQ("2026-11-18T00:00:00", DateTime(2026, 11, 18).toString());   // varsayılan saat
}

// --- Süre hesabı (kayıp sürenin temeli) ------------------------------------------

TEST(DateTimeTest, MinutesUntilSameDay)
{
    const auto start = DateTime::parse("2026-11-18T09:30:00");
    const auto end = DateTime::parse("2026-11-18T10:00:00");
    EXPECT_DOUBLE_EQ(30.0, start.minutesUntil(end));
}

TEST(DateTimeTest, MinutesUntilKeepsSecondsAsFraction)
{
    // 90 saniye = 1,5 dakika. Saniyeleri yuvarlayıp atmıyoruz.
    const auto start = DateTime::parse("2026-11-18T09:30:00");
    const auto end = DateTime::parse("2026-11-18T09:31:30");
    EXPECT_DOUBLE_EQ(1.5, start.minutesUntil(end));
}

TEST(DateTimeTest, MinutesUntilAcrossMidnightAndMonthEnd)
{
    // 30 Kasım 23:50 -> 1 Aralık 00:10 = 20 dakika
    const auto start = DateTime::parse("2026-11-30T23:50:00");
    const auto end = DateTime::parse("2026-12-01T00:10:00");
    EXPECT_DOUBLE_EQ(20.0, start.minutesUntil(end));
}

TEST(DateTimeTest, MinutesUntilAcrossLeapDay)
{
    // 2024 artık yıl: 28 Şubat 23:00 -> 1 Mart 01:00 arası 29 Şubat'ı da içerir.
    // 24 saat (29 Şubat) + 2 saat = 26 saat = 1560 dakika.
    const auto start = DateTime::parse("2024-02-28T23:00:00");
    const auto end = DateTime::parse("2024-03-01T01:00:00");
    EXPECT_DOUBLE_EQ(1560.0, start.minutesUntil(end));
}

TEST(DateTimeTest, MinutesUntilIsNegativeWhenTimesAreReversed)
{
    // Bitiş başlangıçtan önceyse sonuç negatif olur. DateTime genel bir araç
    // olduğu için bunu reddetmez; ters zamanlı denemeyi TaskAttempt reddeder.
    const auto start = DateTime::parse("2026-11-18T10:00:00");
    const auto end = DateTime::parse("2026-11-18T09:45:00");
    EXPECT_DOUBLE_EQ(-15.0, start.minutesUntil(end));
}

TEST(DateTimeTest, PlusMinutesReturnsNewValue)
{
    const auto start = DateTime::parse("2026-11-18T23:50:00");
    EXPECT_EQ("2026-11-19T00:20:00", start.plusMinutes(30).toString());   // gün değişimi
    EXPECT_EQ("2026-11-18T23:51:30", start.plusMinutes(1.5).toString());  // kesirli dakika
    EXPECT_EQ("2026-11-18T23:40:00", start.plusMinutes(-10).toString());
    EXPECT_EQ("2026-11-18T23:50:00", start.toString());                   // orijinal değişmedi
    EXPECT_DOUBLE_EQ(30.0, start.minutesUntil(start.plusMinutes(30)));
}

TEST(DateTimeTest, IsoWeekday)
{
    EXPECT_EQ(4, DateTime(1970, 1, 1).isoWeekday());   // Perşembe (hesabın çıpası)
    EXPECT_EQ(3, DateTime(2026, 11, 18).isoWeekday());  // Çarşamba
    EXPECT_EQ(6, DateTime(2026, 11, 21).isoWeekday());  // Cumartesi
    EXPECT_EQ(7, DateTime(2026, 11, 22).isoWeekday());  // Pazar
    EXPECT_EQ(1, DateTime(2026, 11, 23).isoWeekday());  // Pazartesi
    EXPECT_EQ(5, DateTime(1969, 12, 26).isoWeekday());  // 1970 öncesi: Cuma
}

TEST(DateTimeTest, MinuteOfDay)
{
    EXPECT_EQ(0, DateTime(2026, 11, 18).minuteOfDay());
    EXPECT_EQ(570, DateTime(2026, 11, 18, 9, 30, 45).minuteOfDay());   // saniye atılır
    EXPECT_EQ(1439, DateTime(2026, 11, 18, 23, 59, 0).minuteOfDay());
}

// --- Karşılaştırma -------------------------------------------------------------

TEST(DateTimeTest, ComparisonOperators)
{
    const auto earlier = DateTime::parse("2026-11-18T09:00:00");
    const auto later = DateTime::parse("2026-11-18T09:00:01");

    EXPECT_TRUE(earlier < later);
    EXPECT_TRUE(earlier <= later);
    EXPECT_TRUE(later > earlier);
    EXPECT_TRUE(later >= earlier);
    EXPECT_TRUE(earlier != later);
    EXPECT_TRUE(earlier == DateTime::parse("2026-11-18T09:00:00"));
}

// --- Geçersiz girdiler ------------------------------------------------------------

TEST(DateTimeTest, RejectsWrongFormat)
{
    EXPECT_THROW(DateTime::parse("2026-11-18"), DomainError);              // saat yok
    EXPECT_THROW(DateTime::parse("18.11.2026 09:30:00"), DomainError);     // Türk biçimi
    EXPECT_THROW(DateTime::parse("2026-11-18T09:30"), DomainError);        // saniye yok
    EXPECT_THROW(DateTime::parse("2026-1a-18T09:30:00"), DomainError);     // rakam değil
    EXPECT_THROW(DateTime::parse(""), DomainError);
}

TEST(DateTimeTest, RejectsImpossibleDates)
{
    EXPECT_THROW(DateTime::parse("2026-02-29T10:00:00"), DomainError);   // 2026 artık yıl değil
    EXPECT_THROW(DateTime::parse("2026-13-01T10:00:00"), DomainError);   // 13. ay
    EXPECT_THROW(DateTime::parse("2026-04-31T10:00:00"), DomainError);   // Nisan 30 gün
    EXPECT_THROW(DateTime::parse("2026-11-18T24:00:00"), DomainError);   // saat 0-23
    EXPECT_THROW(DateTime::parse("2026-11-18T09:60:00"), DomainError);   // dakika 0-59
}

TEST(DateTimeTest, AcceptsLeapDayInLeapYears)
{
    EXPECT_NO_THROW(DateTime(2024, 2, 29));   // 4'e bölünür
    EXPECT_NO_THROW(DateTime(2000, 2, 29));   // 400'e bölünür
    EXPECT_THROW(DateTime(1900, 2, 29), DomainError);   // 100'e bölünür ama 400'e bölünmez
}

TEST(DateTimeTest, DomainErrorIsAlsoARuntimeError)
{
    // Genel "catch (const std::runtime_error&)" blokları da DomainError'ı yakalayabilmeli.
    EXPECT_THROW(DateTime::parse("geçersiz"), std::runtime_error);
}
