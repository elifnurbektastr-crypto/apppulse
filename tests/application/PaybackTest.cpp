// İş birimi 4: geri ödeme süresi testleri.

#include "application/Payback.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

#include <limits>

using namespace apppulse::application;
using apppulse::domain::DomainError;

TEST(PaybackTest, MonthsIsCostOverMonthlySavings)
{
    // 40.000 TL maliyet, yıllık 52.666 TL tasarruf: aylık 4.388,83 -> 9,114 ay
    const Payback p = calculatePayback(40'000.0, 52'666.0);
    EXPECT_EQ(PaybackKind::Months, p.kind);
    EXPECT_NEAR(40'000.0 / (52'666.0 / 12.0), p.months, 1e-9);
    EXPECT_NEAR(9.114, p.months, 0.001);
}

TEST(PaybackTest, NegativeFirstYearNetBenefitStillPaysBackLater)
{
    // Onaylanan karar 1: "fayda" = tasarruf. Maliyet 15.000, yıllık tasarruf 5.228:
    // ilk yıl net fayda negatif (-9.772) ama çözüm ~34 ayda kendini öder.
    const Payback p = calculatePayback(15'000.0, 5'228.0);
    EXPECT_EQ(PaybackKind::Months, p.kind);
    EXPECT_GT(p.months, 12.0);          // tutarlılık: ilk yıl zararı = 12 aydan uzun
    EXPECT_NEAR(34.43, p.months, 0.01);
}

TEST(PaybackTest, NoSavingsNeverPaysBack)
{
    EXPECT_EQ(PaybackKind::Never, calculatePayback(5'000.0, 0.0).kind);
    EXPECT_EQ(PaybackKind::Never, calculatePayback(5'000.0, -100.0).kind);
    // Maliyet de 0 olsa bile: geri ödenecek bir şey yok ama fayda da yok.
    EXPECT_EQ(PaybackKind::Never, calculatePayback(0.0, 0.0).kind);
}

TEST(PaybackTest, ZeroCostWithSavingsIsImmediate)
{
    const Payback p = calculatePayback(0.0, 10'000.0);
    EXPECT_EQ(PaybackKind::Immediate, p.kind);
    EXPECT_DOUBLE_EQ(0.0, p.months);
}

TEST(PaybackTest, MoreThanTenYearsIsFlaggedButKeepsTheValue)
{
    // Sınır: tam 120 ay hâlâ "ay"; 120'den uzunu "10 yıldan uzun".
    EXPECT_EQ(PaybackKind::Months, calculatePayback(12'000.0, 1'200.0).kind);   // 120 ay
    const Payback longOne = calculatePayback(12'001.0, 1'200.0);
    EXPECT_EQ(PaybackKind::LongerThanTenYears, longOne.kind);
    EXPECT_GT(longOne.months, 120.0);   // değer kaybolmaz (sıralama için)
}

TEST(PaybackTest, SortKeyPutsNeverLast)
{
    EXPECT_LT(calculatePayback(0.0, 1.0).sortKey(), calculatePayback(1'000.0, 12'000.0).sortKey());  // 0 < 1 ay
    EXPECT_LT(calculatePayback(1'000'000.0, 1.0).sortKey(), calculatePayback(1.0, 0.0).sortKey());   // çok uzun < hiç
    EXPECT_EQ(std::numeric_limits<double>::infinity(), calculatePayback(1.0, 0.0).sortKey());
}

TEST(PaybackTest, NegativeCostIsRejected)
{
    EXPECT_THROW(calculatePayback(-1.0, 1'000.0), DomainError);
}
