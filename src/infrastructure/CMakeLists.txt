# =============================================================================
# infrastructure - dış dünyaya bağlanan katman (SQLite, ileride CSV, simülatör)
# =============================================================================

# --- SQLite ----------------------------------------------------------------------
# SQLite resmi olarak "amalgamation" biçiminde dağıtılır: tüm kütüphane tek bir
# sqlite3.c + sqlite3.h dosyası. Ayrı kurulum gerekmez; GoogleTest'teki gibi
# CMake indirir ve projeyle birlikte derleriz.
#
# URL_HASH: İndirilen dosyanın SHA256 özeti. Dosya değiştirilmişse ya da indirme
# bozulmuşsa CMake hata verir. Dışarıdan kod alırken temel bir güvenlik önlemi.
include(FetchContent)
FetchContent_Declare(
    sqlite
    URL      https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip   # SQLite 3.50.4
    URL_HASH SHA256=1d3049dd0f830a025a53105fc79fd2ab9431aea99e137809d064d8ee8356b032
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(sqlite)

add_library(sqlite3 STATIC ${sqlite_SOURCE_DIR}/sqlite3.c)
# SYSTEM: Bu başlık "dış kütüphane" sayılır; içindeki uyarılar bize gösterilmez.
target_include_directories(sqlite3 SYSTEM PUBLIC ${sqlite_SOURCE_DIR})
# Kullanmadığımız özelliği kapatıyoruz: dışarıdan .dll eklenti yükleme.
# Gereksiz yetenek = gereksiz saldırı yüzeyi.
target_compile_definitions(sqlite3 PRIVATE SQLITE_OMIT_LOAD_EXTENSION)
# Linux/macOS: SQLite iş parçacığı kilitleri için pthread ister (Windows'ta gerekmez).
if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(sqlite3 PUBLIC Threads::Threads)
endif()

# --- Bizim altyapı kodumuz (apppulse_infrastructure) -------------------------------
target_sources(apppulse_infrastructure PRIVATE
    DatabaseError.h
    DatabaseError.cpp
    SqliteDatabase.h
    SqliteDatabase.cpp
    SqliteStatement.h
    SqliteStatement.cpp
    SqliteTransaction.h
    SqliteTransaction.cpp
    SqliteTaskAttemptRepository.h
    SqliteTaskAttemptRepository.cpp
    SqliteQueryHelpers.h
    CsvImport.h
    CsvImport.cpp
    CsvImporter.h
    CsvImporter.cpp
    ActivityRules.h
    ActivityRules.cpp
    ActivityLog.h
    ActivityLog.cpp
    ActivityRecorder.h
    ActivityRecorder.cpp
    SqliteStructureRepository.h
    SqliteStructureRepository.cpp
    SqliteIssueRepository.h
    SqliteIssueRepository.cpp
    SqliteAssumptionsRepository.h
    SqliteAssumptionsRepository.cpp
    SqliteTaskBaselineRepository.h
    SqliteTaskBaselineRepository.cpp
    SimulatorAdapter.h
    SimulatorAdapter.cpp
    DemoScenario.h
    DemoScenario.cpp
    DataCatalog.h
    DataCatalog.cpp
    SqliteInterventionRepository.h
    SqliteInterventionRepository.cpp
    SqliteEscapeCheckRepository.h
    SqliteEscapeCheckRepository.cpp
)

# Altyapının kendi başlıkları için include yolu: "infrastructure/SqliteDatabase.h"
target_include_directories(apppulse_infrastructure PUBLIC ${PROJECT_SOURCE_DIR}/src)

# PRIVATE: SQLite yalnızca altyapının İÇİNDE kullanılır. Başlıklarımız sqlite3.h'yi
# içermez (ileri bildirim kullanıyoruz), bu yüzden altyapıyı kullanan UI katmanı ve application
# SQLite'ı hiç görmez. İleride veritabanı değişirse yalnızca bu klasör değişir.
target_link_libraries(apppulse_infrastructure PRIVATE sqlite3)
