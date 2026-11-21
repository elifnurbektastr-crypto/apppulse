// İş birimi 5: yatırım sızıntısı testleri.

#include "application/InvestmentLeakage.h"

#include "domain/DomainError.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;
using apppulse::testing::FakeStructureRepository;

namespace {
Application makeApplication(std::int64_t id, std::optional<double> investment)
{
    Application application(1, "ERP", investment);
    application.setId(id);
    return application;
}
} // namespace

// --- leakageRatio -----------------------------------------------------------------------

TEST(InvestmentLeakageTest, RatioIsAnnualLossOverInvestment)
{
    // Demo örneği: 273.932 / 2.500.000 ≈ %10,96
    EXPECT_NEAR(273'932.0 / 2'500'000.0, *leakageRatio(273'932.0, 2'500'000.0), 1e-12);
    EXPECT_DOUBLE_EQ(0.0, *leakageRatio(0.0, 1'000.0));   // kayıp yoksa sızıntı 0 (ama tanımlı)
}

TEST(InvestmentLeakageTest, UnknownOrZeroInvestmentHasNoRatio)
{
    // Onaylanan karar 2: Yatırım girilmemişse gösterge yok; uydurulmaz.
    EXPECT_FALSE(leakageRatio(10'000.0, std::nullopt).has_value());
    EXPECT_FALSE(leakageRatio(10'000.0, 0.0).has_value());   // sıfıra bölme yok
}

TEST(InvestmentLeakageTest, RatioCanExceedOneHundredPercent)
{
    // Yıllık kayıp yatırımdan büyük olabilir (karar 5).
    EXPECT_DOUBLE_EQ(1.5, *leakageRatio(150'000.0, 100'000.0));
}

TEST(InvestmentLeakageTest, NegativeLossIsRejected)
{
    EXPECT_THROW(leakageRatio(-1.0, 1'000.0), DomainError);
}

// --- updateInvestmentCost --------------------------------------------------------

TEST(InvestmentLeakageTest, InvestmentCanBeSetAndCleared)
{
    FakeStructureRepository structure({}, {makeApplication(7, std::nullopt)});

    updateInvestmentCost(structure, 7, 2'500'000.0);
    EXPECT_EQ(2'500'000.0, structure.findApplication(7)->investmentCost());

    updateInvestmentCost(structure, 7, std::nullopt);   // "bilinmiyor"a geri dön
    EXPECT_FALSE(structure.findApplication(7)->investmentCost().has_value());
}

TEST(InvestmentLeakageTest, InvalidUpdatesAreRejected)
{
    FakeStructureRepository structure({}, {makeApplication(7, 100.0)});
    EXPECT_THROW(updateInvestmentCost(structure, 99, 1'000.0), DomainError);   // uygulama yok
    EXPECT_THROW(updateInvestmentCost(structure, 7, -1.0), DomainError);       // domain kuralı
    EXPECT_EQ(100.0, structure.findApplication(7)->investmentCost());          // eski değer korunur
}
