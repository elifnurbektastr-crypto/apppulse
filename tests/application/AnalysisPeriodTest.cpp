// Tampon 17b (karar 4): İçe aktarılan veride analiz dönemi = son tam takvim ayı.

#include "application/AnalysisPeriod.h"
#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;

TEST(AnalysisPeriodTest, LastFullMonthInsideTheData)
{
    // Plandaki örnek: 15 Eylül – 20 Kasım -> Ekim.
    const AnalysisPeriod p = chooseAnalysisPeriod(DateTime(2026, 9, 15, 9), DateTime(2026, 11, 20, 16));
    EXPECT_EQ(DateTime(2026, 10, 1), p.start);
    EXPECT_EQ(DateTime(2026, 11, 1), p.end);
    EXPECT_TRUE(p.fullMonth);
}

TEST(AnalysisPeriodTest, DataEndingOnTheLastDayCountsThatMonth)
{
    // Demo gibi: 1 Ekim – 30 Kasım -> Kasım.
    const AnalysisPeriod p = chooseAnalysisPeriod(DateTime(2026, 10, 1, 8), DateTime(2026, 11, 30, 17));
    EXPECT_EQ(DateTime(2026, 11, 1), p.start);
    EXPECT_EQ(DateTime(2026, 12, 1), p.end);
}

TEST(AnalysisPeriodTest, WeekendGapsAtTheMonthEdgesAreTolerated)
{
    // Kasım 2026: ilk iş günü 2'si (Pzt), son iş günü 27'si (Cuma). Yalnızca hafta içi veri
    // de "tam ay" sayılmalı (3 günlük hoşgörü).
    const AnalysisPeriod p = chooseAnalysisPeriod(DateTime(2026, 11, 2, 9), DateTime(2026, 11, 27, 17));
    EXPECT_EQ(DateTime(2026, 11, 1), p.start);
    EXPECT_EQ(DateTime(2026, 12, 1), p.end);
    EXPECT_TRUE(p.fullMonth);
}

TEST(AnalysisPeriodTest, NoFullMonthUsesTheWholeRange)
{
    // 5 – 20 Kasım: tam ay yok -> verinin tamamı (gün başından son günün ertesine), uyarılı.
    const AnalysisPeriod p = chooseAnalysisPeriod(DateTime(2026, 11, 5, 9, 30), DateTime(2026, 11, 20, 16));
    EXPECT_EQ(DateTime(2026, 11, 5), p.start);
    EXPECT_EQ(DateTime(2026, 11, 21), p.end);
    EXPECT_FALSE(p.fullMonth);
}

TEST(AnalysisPeriodTest, YearBoundary)
{
    // 10 Kasım – 5 Ocak: Aralık tam.
    const AnalysisPeriod p = chooseAnalysisPeriod(DateTime(2026, 11, 10), DateTime(2027, 1, 5));
    EXPECT_EQ(DateTime(2026, 12, 1), p.start);
    EXPECT_EQ(DateTime(2027, 1, 1), p.end);
    EXPECT_THROW(chooseAnalysisPeriod(DateTime(2027, 1, 5), DateTime(2026, 11, 10)), DomainError);
}
