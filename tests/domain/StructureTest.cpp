// Organization, Application ve Module testleri. Üçü de küçük ve aynı kalıpta
// (ad + üst kayıt kimliği + doğrulama); tek dosyada tutuyoruz.

#include "domain/Application.h"
#include "domain/DomainError.h"
#include "domain/Module.h"
#include "domain/Organization.h"

#include <gtest/gtest.h>

#include <limits>

using namespace apppulse::domain;

TEST(OrganizationTest, StoresNameAndId)
{
    Organization organization("Demo Lojistik A.Ş.");
    EXPECT_EQ("Demo Lojistik A.Ş.", organization.name());
    EXPECT_FALSE(organization.id().has_value());

    organization.setId(3);
    EXPECT_EQ(3, organization.id());
    EXPECT_THROW(organization.setId(0), DomainError);
}

TEST(OrganizationTest, RejectsBlankName)
{
    EXPECT_THROW(Organization(""), DomainError);
    EXPECT_THROW(Organization("   "), DomainError);
}

TEST(ApplicationTest, InvestmentCostIsOptional)
{
    // Yatırım tutarı girilmemişse "bilinmiyor"dur; 0 TL değil.
    const Application withoutCost(1, "ERP");
    EXPECT_FALSE(withoutCost.investmentCost().has_value());

    const Application withCost(1, "ERP", 2'500'000.0);
    EXPECT_EQ(2'500'000.0, withCost.investmentCost());
}

TEST(ApplicationTest, InvestmentCostCanBeChangedOrCleared)
{
    Application application(1, "ERP");
    application.setInvestmentCost(1'000'000.0);
    EXPECT_EQ(1'000'000.0, application.investmentCost());

    application.setInvestmentCost(std::nullopt);
    EXPECT_FALSE(application.investmentCost().has_value());
}

TEST(ApplicationTest, RejectsInvalidValues)
{
    EXPECT_THROW(Application(1, "ERP", -1.0), DomainError);
    EXPECT_THROW(Application(1, "ERP", std::numeric_limits<double>::quiet_NaN()), DomainError);
    EXPECT_THROW(Application(0, "ERP"), DomainError);
    EXPECT_THROW(Application(1, ""), DomainError);

    Application application(1, "ERP", 100.0);
    EXPECT_THROW(application.setInvestmentCost(-5.0), DomainError);
    EXPECT_EQ(100.0, application.investmentCost());   // eski değer korunur
}

TEST(ModuleTest, AnnualAttemptVolumeIsOptionalAndPositive)
{
    // Tampon 14b: boş = bilinmiyor; varsa > 0.
    Module module(4, "Stok");
    EXPECT_FALSE(module.annualAttemptVolume().has_value());
    module.setAnnualAttemptVolume(2'730.0);
    EXPECT_EQ(2'730.0, module.annualAttemptVolume());
    EXPECT_THROW(module.setAnnualAttemptVolume(0.0), DomainError);
    EXPECT_THROW(module.setAnnualAttemptVolume(-5.0), DomainError);
    EXPECT_EQ(2'730.0, module.annualAttemptVolume());   // geçersiz değer eskisini bozmaz
    module.setAnnualAttemptVolume(std::nullopt);
    EXPECT_FALSE(module.annualAttemptVolume().has_value());
}

TEST(ModuleTest, StoresDataAndValidates)
{
    const Module module(4, "Stok");
    EXPECT_EQ(4, module.applicationId());
    EXPECT_EQ("Stok", module.name());

    EXPECT_THROW(Module(0, "Stok"), DomainError);
    EXPECT_THROW(Module(4, " "), DomainError);
}
