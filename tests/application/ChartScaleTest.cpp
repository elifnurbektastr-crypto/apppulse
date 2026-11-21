#include "application/ChartScale.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::application;

TEST(ChartScaleTest, RoundsTheDemoLossRangeToRoundNumbers)
{
    // Demonun en büyük yıllık kaybı 87.777 TL: kaba adım 17.555 -> 20.000.
    const AxisScale scale = niceScale(0.0, 87777.10);
    EXPECT_DOUBLE_EQ(0.0, scale.min);
    EXPECT_DOUBLE_EQ(100000.0, scale.max);
    EXPECT_DOUBLE_EQ(20000.0, scale.step);
    EXPECT_EQ((std::vector<double>{0.0, 20000.0, 40000.0, 60000.0, 80000.0, 100000.0}), scale.ticks);
}

TEST(ChartScaleTest, NegativeValuesKeepZeroAsATick)
{
    // Net fayda aralığı -12.229 … 46.948: sıfır çizgisi eksende olmalı.
    const AxisScale scale = niceScale(-12229.0, 46948.0);
    EXPECT_DOUBLE_EQ(-20000.0, scale.min);
    EXPECT_DOUBLE_EQ(60000.0, scale.max);
    EXPECT_EQ((std::vector<double>{-20000.0, 0.0, 20000.0, 40000.0, 60000.0}), scale.ticks);
}

TEST(ChartScaleTest, UsesTwoAndAHalfSteps)
{
    const AxisScale scale = niceScale(0.0, 12.0);   // kaba 2,4 -> 2,5
    EXPECT_DOUBLE_EQ(2.5, scale.step);
    EXPECT_DOUBLE_EQ(12.5, scale.max);
    EXPECT_EQ(6u, scale.ticks.size());
}

TEST(ChartScaleTest, SingleValueOpensFromZero)
{
    const AxisScale positive = niceScale(5.0, 5.0);
    EXPECT_DOUBLE_EQ(0.0, positive.min);
    EXPECT_DOUBLE_EQ(5.0, positive.max);

    const AxisScale negative = niceScale(-10.0, -10.0);
    EXPECT_DOUBLE_EQ(-10.0, negative.min);
    EXPECT_DOUBLE_EQ(0.0, negative.max);

    const AxisScale zero = niceScale(0.0, 0.0);   // tüm kayıplar 0 olabilir
    EXPECT_DOUBLE_EQ(0.0, zero.min);
    EXPECT_NEAR(1.0, zero.max, 1e-12);
}

TEST(ChartScaleTest, FractionMapsTheAxisToZeroOne)
{
    const AxisScale scale = niceScale(-20000.0, 60000.0);
    EXPECT_DOUBLE_EQ(0.0, scale.fraction(-20000.0));
    EXPECT_DOUBLE_EQ(0.25, scale.fraction(0.0));
    EXPECT_DOUBLE_EQ(1.0, scale.fraction(60000.0));
}

TEST(ChartScaleTest, RejectsInvalidInput)
{
    EXPECT_THROW(niceScale(10.0, 0.0), apppulse::domain::DomainError);
    EXPECT_THROW(niceScale(0.0, 10.0, 0), apppulse::domain::DomainError);
}
