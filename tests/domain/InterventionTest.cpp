#include "domain/Intervention.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;

TEST(InterventionTest, StoresItsData)
{
    const Intervention fix(3, DateTime(2026, 11, 9), std::string("Sürücü güncellendi"));
    EXPECT_EQ(3, fix.issueId());
    EXPECT_EQ(DateTime(2026, 11, 9), fix.appliedAt());
    EXPECT_EQ("Sürücü güncellendi", fix.note());
    EXPECT_FALSE(fix.id().has_value());
}

TEST(InterventionTest, NoteIsOptional)
{
    const Intervention fix(3, DateTime(2026, 11, 9));
    EXPECT_FALSE(fix.note().has_value());
}

TEST(InterventionTest, RejectsInvalidIds)
{
    EXPECT_THROW(Intervention(0, DateTime(2026, 11, 9)), DomainError);
    Intervention fix(3, DateTime(2026, 11, 9));
    EXPECT_THROW(fix.setId(0), DomainError);
}
