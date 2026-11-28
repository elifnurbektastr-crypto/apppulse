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
    infrastructure/SqliteDatabaseTest.cpp
    infrastructure/SqliteStatementTest.cpp
    infrastructure/SqliteTransactionTest.cpp
    infrastructure/SqliteTaskAttemptRepositoryTest.cpp
    domain/StructureTest.cpp
    infrastructure/SqliteStructureRepositoryTest.cpp
    infrastructure/SqliteIssueRepositoryTest.cpp
    infrastructure/SqliteAssumptionsRepositoryTest.cpp
    domain/TaskBaselineTest.cpp
    infrastructure/SqliteTaskBaselineRepositoryTest.cpp
    application/StatisticsTest.cpp
    application/BaselineCalculatorTest.cpp
    application/LossCalculatorTest.cpp
    application/CostAndAllocationTest.cpp
    application/IssueEffectsTest.cpp
    application/AnnualVolumeTest.cpp
    application/AnalysisPeriodTest.cpp
    application/AnalyticsServiceTest.cpp
    application/BudgetPlannerTest.cpp
    application/ImprovementPlannerTest.cpp
    infrastructure/SimulatorAdapterTest.cpp
    infrastructure/DemoScenarioTest.cpp
    application/DashboardServiceTest.cpp
    application/RootCauseAdvisorTest.cpp
    application/ScenarioAnalyzerTest.cpp
    application/PaybackTest.cpp
    application/InvestmentLeakageTest.cpp
    domain/InterventionTest.cpp
    infrastructure/SqliteInterventionRepositoryTest.cpp
    application/ImpactReportServiceTest.cpp
    application/ChartScaleTest.cpp
    application/CsvReportTest.cpp
    infrastructure/SqliteEscapeCheckRepositoryTest.cpp
    application/EscapeCheckServiceTest.cpp
    application/ComparativeCheckTest.cpp
    application/AssumptionChangesTest.cpp
    validation/ValidationScenariosTest.cpp
    application/SizeBandsTest.cpp
    infrastructure/ElleTestDataTest.cpp
    infrastructure/CsvImportTest.cpp
    infrastructure/CsvImporterTest.cpp
    infrastructure/AcceptanceDataTest.cpp
    infrastructure/AgentEndToEndTest.cpp
    infrastructure/FixRecordingTest.cpp
    infrastructure/CompanyScenariosTest.cpp
    infrastructure/DataCatalogTest.cpp
    infrastructure/ActivityTest.cpp
    infrastructure/ActivityRecorderTest.cpp
)

# Testlerin ortak yardımcıları için: #include "support/TestDatabase.h"
target_include_directories(apppulse_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Testler core'a (o da domain'e) ve GoogleTest'e bağlanır.
# GTest::gtest_main: main() fonksiyonunu GoogleTest sağlar; biz sadece TEST yazarız.
# apppulse_compile_options: /utf-8 dahil; olmazsa testlerdeki Türkçe metinler bozulur.
target_link_libraries(apppulse_tests PRIVATE
    apppulse_core
    apppulse_validation_lib   # Tampon 11: doğrulama deneyinin bulguları testlerle sabitlenir
    apppulse_compile_options
    GTest::gtest_main
)

# Testlerin ihtiyaç duyduğu yollar, derleme zamanında koda sabit olarak verilir:
#   APPPULSE_SCHEMA_PATH: gerçek şema dosyası (testler şemanın SQLite'ta
#                         gerçekten çalıştığını doğrular).
#   APPPULSE_TEST_TMP_DIR: dosya tabanlı veritabanı testleri için klasör.
#     Neden sistemin TEMP klasörü değil? Windows kullanıcı adı Türkçe karakter
#     içerdiğinde (C:\Users\ÖĞRENCİ...) TEMP yolu UTF-8 olmayan kodlamayla gelir ve
#     SQLite'a doğru aktarılamayabilir. Derleme klasörü (C:/dev/...) güvenli.
target_compile_definitions(apppulse_tests PRIVATE
    APPPULSE_SCHEMA_PATH="${PROJECT_SOURCE_DIR}/data/schema.sql"
    APPPULSE_TEST_TMP_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)

# Testleri tek tek ctest'e tanıtır. Böylece 'ctest' çıktısında her TEST ayrı
# satır olarak görünür.
include(GoogleTest)
gtest_discover_tests(apppulse_tests)

# Katman kuralı (domain ve application dış katmanları görmez): #include satırlarının denetimi.
add_test(NAME KatmanKurali
         COMMAND ${CMAKE_COMMAND} -DKATMAN_KOK=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/KatmanKurali.cmake)
