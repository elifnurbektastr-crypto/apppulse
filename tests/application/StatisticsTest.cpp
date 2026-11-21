#include "application/Statistics.h"

#include <gtest/gtest.h>

#include <vector>

using apppulse::application::median;

TEST(StatisticsTest, MedianOfOddCountIsTheMiddleValue)
{
    EXPECT_EQ(12.0, median({13.0, 10.0, 12.0, 11.0, 480.0}));   // sırasız verilse de
}

TEST(StatisticsTest, MedianOfEvenCountAveragesTheTwoMiddleValues)
{
    EXPECT_EQ(11.5, median({10.0, 11.0, 12.0, 13.0}));
}

TEST(StatisticsTest, MedianIsRobustToExtremeValues)
{
    // Karar 9'un gerekçesi: Tek bir uç değer ortalamayı 105'e çıkarır,
    // medyan ise 12'de kalır.
    const std::vector<double> durations = {10.0, 11.0, 12.0, 13.0, 480.0};
    double sum = 0.0;
    for (double d : durations) {
        sum += d;
    }
    EXPECT_DOUBLE_EQ(105.2, sum / static_cast<double>(durations.size()));
    EXPECT_EQ(12.0, median(durations));
}

TEST(StatisticsTest, MedianOfEmptyListIsEmpty)
{
    EXPECT_FALSE(median({}).has_value());
}

TEST(StatisticsTest, MedianDoesNotReorderCallersList)
{
    // Parametre değerle alındığı için çağıranın listesi sıralanmamalı.
    const std::vector<double> original = {3.0, 1.0, 2.0};
    std::vector<double> copy = original;
    median(copy);
    EXPECT_EQ(original, copy);
}
