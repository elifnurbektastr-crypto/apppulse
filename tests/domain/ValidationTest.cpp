#include "domain/Validation.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

#include <limits>
#include <string>

using namespace apppulse::domain;
using namespace apppulse::domain::validation;

TEST(ValidationTest, ValidValuesPassSilently)
{
    EXPECT_NO_THROW(requireFinite(3.14, "x"));
    EXPECT_NO_THROW(requireAtLeast(0.0, 0.0, "x"));       // sınır dahil
    EXPECT_NO_THROW(requireGreaterThan(0.001, 0.0, "x"));
    EXPECT_NO_THROW(requireBetween(1.0, 0.0, 1.0, "x"));  // sınır dahil
    EXPECT_NO_THROW(requireNotBlank("Excel", "x"));
    EXPECT_NO_THROW(requirePositiveId(1, "x"));
}

TEST(ValidationTest, InvalidValuesThrow)
{
    EXPECT_THROW(requireFinite(std::numeric_limits<double>::quiet_NaN(), "x"), DomainError);
    EXPECT_THROW(requireAtLeast(-0.1, 0.0, "x"), DomainError);
    EXPECT_THROW(requireGreaterThan(0.0, 0.0, "x"), DomainError);   // sınır HARİÇ
    EXPECT_THROW(requireBetween(1.1, 0.0, 1.0, "x"), DomainError);
    EXPECT_THROW(requirePositiveId(0, "x"), DomainError);
}

TEST(ValidationTest, BlankTextIncludesWhitespaceOnly)
{
    EXPECT_THROW(requireNotBlank("", "x"), DomainError);
    EXPECT_THROW(requireNotBlank("   \t", "x"), DomainError);
    EXPECT_NO_THROW(requireNotBlank("  ş  ", "x"));   // Türkçe harf boşluk sayılmamalı
}

TEST(ValidationTest, MessageIsReadable)
{
    // Mesaj alan adını içermeli ve sayıları "1.330000" değil "1.33" diye yazmalı.
    try {
        requireAtLeast(0.5, 1.33, "Yavaşlık eşiği");
        FAIL() << "DomainError bekleniyordu";
    } catch (const DomainError& e) {
        const std::string message = e.what();
        EXPECT_NE(message.find("Yavaşlık eşiği"), std::string::npos) << message;
        EXPECT_NE(message.find("1.33"), std::string::npos) << message;
        EXPECT_EQ(message.find("1.330000"), std::string::npos) << message;
    }
}
