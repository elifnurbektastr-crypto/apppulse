// Tampon 10a: "Kaydet" sonrası "önce → sonra" metni.

#include "application/AssumptionChanges.h"

#include <gtest/gtest.h>

#include <limits>

using namespace apppulse::application;
using namespace apppulse::domain;

TEST(AssumptionChangesTest, TurkishNumbersUseDotForThousandsAndCommaForDecimals)
{
    EXPECT_EQ("2.500.000", turkishNumber(2500000.0, 0));
    EXPECT_EQ("300", turkishNumber(300.0, 0));
    EXPECT_EQ("1.000", turkishNumber(1000.0, 0));
    EXPECT_EQ("999", turkishNumber(999.0, 0));
    EXPECT_EQ("1,33", turkishNumber(1.333, 2));
    EXPECT_EQ("0,30", turkishNumber(0.3, 2));
    EXPECT_EQ("-9.772", turkishNumber(-9771.53, 0));
    EXPECT_EQ("12.345,68", turkishNumber(12345.678, 2));
    EXPECT_EQ("0", turkishNumber(-0.2, 0));   // "-0" yazılmaz
    EXPECT_EQ("—", turkishNumber(std::numeric_limits<double>::quiet_NaN(), 0));
}

TEST(AssumptionChangesTest, NothingChangedMeansAnEmptyList)
{
    const Assumptions a(300.0);
    EXPECT_TRUE(describeAssumptionChanges(a, a, 2500000.0, 2500000.0).empty());
    EXPECT_TRUE(describeAssumptionChanges(a, a, std::nullopt, std::nullopt).empty());
}

TEST(AssumptionChangesTest, EachChangedFieldIsDescribedInFormOrder)
{
    const Assumptions before(300.0);
    Assumptions after(450.0);
    after.setConfidenceDelta(0.2);
    after.setConfidenceWeight(DataSource::Otomatik, 0.8);

    const auto changes = describeAssumptionChanges(before, after, 2500000.0, 2500000.0);
    ASSERT_EQ(3u, changes.size());
    EXPECT_EQ("saatlik maliyet 300 → 450 TL/saat", changes[0]);
    EXPECT_EQ("güven payı ±0,10 → ±0,20", changes[1]);
    EXPECT_EQ("güven katsayısı (Otomatik ölçüm) 0,90 → 0,80", changes[2]);
}

TEST(AssumptionChangesTest, InvestmentCanBecomeUnknownOrKnown)
{
    const Assumptions a(300.0);
    EXPECT_EQ((std::vector<std::string>{"yatırım 2.500.000 TL → bilinmiyor"}),
              describeAssumptionChanges(a, a, 2500000.0, std::nullopt));
    EXPECT_EQ((std::vector<std::string>{"yatırım bilinmiyor → 1.000.000 TL"}),
              describeAssumptionChanges(a, a, std::nullopt, 1000000.0));
    EXPECT_EQ((std::vector<std::string>{"yatırım 2.500.000 TL → 3.000.000 TL"}),
              describeAssumptionChanges(a, a, 2500000.0, 3000000.0));
}

TEST(AssumptionChangesTest, SlownessThresholdAndTheNewSourceAreIncluded)
{
    const Assumptions before(300.0);
    Assumptions after(300.0);
    after.setSlownessThreshold(1.5);
    after.setConfidenceWeight(DataSource::SupheliKacis, 0.2);
    const auto changes = describeAssumptionChanges(before, after, std::nullopt, std::nullopt);
    ASSERT_EQ(2u, changes.size());
    EXPECT_EQ("yavaşlık eşiği ×1,33 → ×1,50", changes[0]);
    EXPECT_EQ("güven katsayısı (Şüpheli kaçış (teyitsiz)) 0,30 → 0,20", changes[1]);
}
