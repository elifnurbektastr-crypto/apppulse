# =============================================================================
# apppulse_tests - birim testleri (GoogleTest)
# =============================================================================
# Neden GoogleTest? C++'ta en yaygın test kütüphanesi; hata mesajları açıklayıcı,
# Visual Studio Test Explorer onu doğrudan tanır.
# Alternatif: Catch2 (daha az tören, tek başlık). İkisi de iş görür; özet ikisini
# de kabul ediyor, yaygınlık nedeniyle GoogleTest seçildi.
#
# Neden FetchContent? GoogleTest'i elle indirip kurman gerekmesin. CMake ilk
# yapılandırmada belirli sürümü internetten indirir ve projeyle birlikte derler.
# Sürümü sabitliyoruz (v1.17.0): herkes aynı sürümle derler, "bende çalışıyordu"
# sorunu olmaz.

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# Windows/MSVC'ye özel: GoogleTest'in C çalışma zamanı kütüphanesi ayarını
# bizim projemizle aynı yapar. Yapılmazsa "LNK2038: mismatch detected for
# 'RuntimeLibrary'" bağlama hatası alınır.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
# GoogleTest'in kendi kurulum (install) kurallarına ihtiyacımız yok.
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

add_executable(apppulse_tests
    domain/ProjectInfoTest.cpp
    domain/EnumsTest.cpp
    domain/DateTimeTest.cpp
    domain/AssumptionsTest.cpp
    domain/ValidationTest.cpp
    domain/UsageEventTest.cpp
    domain/TaskAttemptTest.cpp
    domain/IssueTest.cpp
)

# Testler domain'e ve GoogleTest'e bağlanır.
# GTest::gtest_main: main() fonksiyonunu GoogleTest sağlar; biz sadece TEST yazarız.
target_link_libraries(apppulse_tests PRIVATE
    apppulse_domain
    GTest::gtest_main
)

# Testleri tek tek ctest'e tanıtır. Böylece 'ctest' çıktısında her TEST ayrı
# satır olarak görünür.
include(GoogleTest)
gtest_discover_tests(apppulse_tests)
