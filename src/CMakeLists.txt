# =============================================================================
# src/ - katmanlar ve CMake hedefleri (PROJE_OZETI.md, Bölüm 5)
# =============================================================================
#   apppulse_domain  statik kütüphane: saf C++, hiçbir şeye bağımlı değil
#   apppulse_core    statik kütüphane: application + infrastructure
#   apppulse_ui      çalıştırılabilir program (Qt)       -> sonraki adımlarda
#
# Bağımlılık yönü yalnızca içe doğru: ui -> core -> domain.
# target_link_libraries satırları bu kuralın CMake'teki karşılığıdır; domain
# hiçbir şeye bağlanmadığı için oradan SQLite/Qt'ye ulaşmak derleme hatası olur.

add_subdirectory(domain)

# --- apppulse_core --------------------------------------------------------------
# Hedefi burada boş tanımlıyoruz; kaynak dosyalarını her katman kendi klasöründe
# target_sources ile ekliyor. Böylece application ve infrastructure ayrı
# klasörlerde kalır ama tek kütüphanede birleşir.
#
# Neden application ve infrastructure ayrı kütüphane değil? Özetteki karar bu
# (tek "core"). Ayrılsaydı application'ın infrastructure'a bağımlı OLMADIĞINI
# CMake de denetlerdi; şimdilik bu kuralı include satırlarıyla göz kontrolü
# yaparak koruyoruz. Proje büyürse ayırmak kolay.
add_library(apppulse_core STATIC)
target_link_libraries(apppulse_core
    PUBLIC  apppulse_domain             # core'u kullanan, domain'i de görür
    PRIVATE apppulse_compile_options)

add_subdirectory(application)
add_subdirectory(infrastructure)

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
