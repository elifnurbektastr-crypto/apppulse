# =============================================================================
# src/ - katmanlar ve CMake hedefleri (PROJE_OZETI.md, Bölüm 5)
# =============================================================================
#   apppulse_domain  statik kütüphane: saf C++, hiçbir şeye bağımlı değil
#   apppulse_application    statik kütüphane: hesaplar; yalnızca domain'e bağlı
#   apppulse_infrastructure statik kütüphane: SQLite, içe aktarma, simülatör
#   apppulse_core           ikisini birlikte veren INTERFACE hedefi (programlar ve testler bunu kullanır)
#   apppulse_ui      çalıştırılabilir program (Qt)       -> sonraki adımlarda
#
# Bağımlılık yönü yalnızca içe doğru: ui -> core -> domain.
# target_link_libraries satırları bu kuralın CMake'teki karşılığıdır; domain
# hiçbir şeye bağlanmadığı için oradan SQLite/Qt'ye ulaşmak derleme hatası olur.

add_subdirectory(domain)

# --- apppulse_application ve apppulse_infrastructure -------------------------------
# İlk tasarımda ikisi tek "core" kütüphanesiydi ve application'ın infrastructure'a
# bağlanmaması yalnızca göz kontrolüyle korunuyordu. Artık ayrı kütüphaneler:
#   - application yalnızca domain'e bağlanır. SQLite ve Qt'nin include yolları ona
#     hiç ulaşmaz: application'da #include <sqlite3.h> ya da <QString> derleme hatasıdır.
#   - infrastructure application'a bağlanabilir (dış katman iç katmanı kullanır; ör.
#     demo kurulumu baseline hesabını çağırır). Tersi yasak.
#   - Bütün başlıklar aynı src/ kökünden bulunduğu için "infrastructure/..." başlığını
#     içermek derleyiciye görünmez; bunu tests/KatmanKurali.cmake denetler (ctest'te
#     ve yapılandırmada).
add_library(apppulse_application STATIC)
target_link_libraries(apppulse_application
    PUBLIC  apppulse_domain
    PRIVATE apppulse_compile_options)

add_library(apppulse_infrastructure STATIC)
target_link_libraries(apppulse_infrastructure
    PUBLIC  apppulse_application apppulse_domain
    PRIVATE apppulse_compile_options)

# Programlar ve testler iki katmanı birlikte kullanır (kompozisyon kökü).
add_library(apppulse_core INTERFACE)
target_link_libraries(apppulse_core INTERFACE apppulse_application apppulse_infrastructure)

add_subdirectory(application)
add_subdirectory(infrastructure)

# Katman kuralı yapılandırmada da denetlenir: ihlal varsa proje hiç yapılandırılmaz.
include(${PROJECT_SOURCE_DIR}/tests/KatmanKurali.cmake)

# Konsol demo programı (Qt'den önce uçtan uca çalıştırma ve rakam doğrulama).
add_subdirectory(demo)

# Doğrulama deneyi (Tampon 11): gerçek kaybı bilinen senaryolarla yöntemi sınar.
add_subdirectory(validation)

# --- Qt paneli (İSTEĞE BAĞLI) -----------------------------------------------------
# Qt bulunamazsa panel atlanır; çekirdek ve testler yine derlenir (onaylanan karar 5).
# Qt'nin yeri: -DAPPPULSE_QT_DIR=... ile değiştirilebilir. Varsayılan, aqtinstall ile
# kurduğumuz klasör. CMAKE_PREFIX_PATH, CMake'in paketleri aradığı yerlerin listesidir.
set(APPPULSE_QT_DIR "C:/Qt/6.8.3/msvc2022_64" CACHE PATH "Qt 6 kurulum klasörü (msvc2022_64)")
list(APPEND CMAKE_PREFIX_PATH "${APPPULSE_QT_DIR}")
find_package(Qt6 COMPONENTS Widgets QUIET)
if(Qt6_FOUND)
    message(STATUS "Qt ${Qt6_VERSION} bulundu: panel (apppulse_ui) derlenecek")
    add_subdirectory(ui)
    if(WIN32)
        add_subdirectory(agent)   # Tampon 18c: ölçüm ajanı (Windows API)
    endif()
else()
    message(STATUS "Qt 6 bulunamadı: panel (apppulse_ui) atlanıyor; çekirdek ve testler derlenecek")
endif()
