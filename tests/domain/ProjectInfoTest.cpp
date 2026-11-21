// Testler, test ettikleri katmanla aynı klasör yapısını izler:
//   src/domain/ProjectInfo.cpp  <->  tests/domain/ProjectInfoTest.cpp
// Neden? Hangi sınıfın testinin nerede olduğu tahmin edilebilir olsun.

#include "domain/ProjectInfo.h"

#include <gtest/gtest.h>

using namespace apppulse::domain;

// TEST(GrupAdı, TestAdı): GoogleTest'in temel makrosu.
// EXPECT_EQ(beklenen, gerçek): Eşit değilse testi başarısız sayar ama devam eder.
// (ASSERT_EQ ise başarısızlıkta o testi hemen durdurur.)

TEST(ProjectInfoTest, ProjectNameIsAppPulse)
{
    EXPECT_EQ("AppPulse", projectName());
}

TEST(ProjectInfoTest, VersionComesFromCMake)
{
    // Sürüm CMakeLists.txt içindeki project(... VERSION 0.1.0) satırından gelir.
    // Bu test, CMake -> C++ aktarımının çalıştığını doğrular.
    EXPECT_EQ("0.1.0", projectVersion());
}
