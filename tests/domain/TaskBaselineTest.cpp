#include "domain/TaskBaseline.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;

TEST(TaskBaselineTest, StoresItsData)
{
    const TaskBaseline baseline(1, "stok_guncelleme", 12.0, BaselineMethod::Manuel);
    EXPECT_EQ(1, baseline.moduleId());
    EXPECT_EQ("stok_guncelleme", baseline.taskType());
    EXPECT_DOUBLE_EQ(12.0, baseline.expectedMinutes());
    EXPECT_EQ(BaselineMethod::Manuel, baseline.method());
}

TEST(TaskBaselineTest, RejectsNonPositiveDurationAndBlankTaskType)
{
    // Şema: expected_minutes > 0
    EXPECT_THROW(TaskBaseline(1, "stok_guncelleme", 0.0, BaselineMethod::Manuel), DomainError);
    EXPECT_THROW(TaskBaseline(1, "stok_guncelleme", -3.0, BaselineMethod::Manuel), DomainError);
    EXPECT_THROW(TaskBaseline(1, " ", 12.0, BaselineMethod::Manuel), DomainError);
    EXPECT_THROW(TaskBaseline(0, "stok_guncelleme", 12.0, BaselineMethod::Manuel), DomainError);
}
