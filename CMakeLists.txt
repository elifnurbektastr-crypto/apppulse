# =============================================================================
# AppPulse - kök CMake dosyası
# =============================================================================
# CMake nedir? Derleyiciye doğrudan komut yazmak yerine "hangi dosyalardan hangi
# kütüphane/program üretilecek" bilgisini tarif ettiğimiz araç. CMake bu tariften
# Visual Studio projesi (ya da Makefile, Ninja dosyası) üretir.
# Alternatif: Elle Visual Studio .sln projesi yapmak. Ama o yalnızca Windows'ta
# çalışır; CMake her platformda ve her IDE'de aynı tarifle çalışır.

# Hangi CMake sürümüyle yazıldığını belirtir. 3.20 yeterince yeni ve yaygın.
cmake_minimum_required(VERSION 3.20)

# LANGUAGES C CXX: Kendi kodumuz C++, ama SQLite C dilinde yazılmış; onu da
# derleyebilmek için C dilini de etkinleştiriyoruz.
project(AppPulse
    VERSION 0.1.0
    DESCRIPTION "Yazilim yatiriminin neden karsiligini vermedigini olcen karar destek platformu"
    LANGUAGES C CXX)

# --- C++ standardı -----------------------------------------------------------
# Neden C++17? std::optional, std::string_view, yapılandırılmış bağlama
# (auto [a, b] = ...) gibi işimize yarayacak özellikler var ve tüm derleyiciler
# tam destekliyor. C++20 de olurdu ama gerek yok; proje özeti C++17 diyor.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)   # Desteklenmiyorsa sessizce eski standarda düşme, hata ver.
set(CMAKE_CXX_EXTENSIONS OFF)         # Derleyiciye özel uzantılar yerine standart C++.

# --- Derleyici ayarları (yalnızca BİZİM kodumuz için) ---------------------------
# Neden add_compile_options (her şeye uygula) değil de ayrı bir hedef?
#   Dışarıdan aldığımız kodu (SQLite, GoogleTest) kendi sıkı uyarı ayarlarımızla
#   derlemek, düzeltemeyeceğimiz yüzlerce uyarı üretir ve bizim uyarılarımız
#   kalabalıkta kaybolur. INTERFACE kütüphanesi kendisi derlenmez; yalnızca
#   ona bağlanan hedeflere ayarlarını taşır. Her hedefimiz şöyle bağlanır:
#       target_link_libraries(hedef PRIVATE apppulse_compile_options)
add_library(apppulse_compile_options INTERFACE)
if(MSVC)
    # /utf-8: Kaynak dosyalar UTF-8. Bu olmadan MSVC Türkçe karakterli
    #         yorumları/metinleri yanlış okuyabilir (ğ, ş, İ bozulur).
    # /W4:    Yüksek uyarı seviyesi; hataları erken yakalamak için.
    # /permissive-: Standarda sıkı uyum.
    target_compile_options(apppulse_compile_options INTERFACE /utf-8 /W4 /permissive-)
else()
    target_compile_options(apppulse_compile_options INTERFACE -Wall -Wextra -Wpedantic)
endif()

# --- Kaynak kod ve testler ---------------------------------------------------------
# Hedeflerin (domain, core, ileride ui) tanımı src/CMakeLists.txt içinde.
add_subdirectory(src)

# Testler isteğe bağlı: -DAPPPULSE_BUILD_TESTS=OFF ile kapatılabilir.
option(APPPULSE_BUILD_TESTS "GoogleTest birim testlerini derle" ON)
if(APPPULSE_BUILD_TESTS)
    enable_testing()          # 'ctest' komutunun testleri bulmasını sağlar.
    add_subdirectory(tests)
endif()

# --- Tampon 18a: Dağıtım paketi (CPack, ZIP) ------------------------------------------------
# VC++ çalışma zamanı DLL'leri (msvcp140.dll, vcruntime140.dll ...) programın yanına konur
# ("app-local" dağıtım, Microsoft'un izin verdiği yol): Visual Studio kurulu olmayan bilgisayarda
# da program açılır. Ayrı bir "vc_redist" kurulumu gerekmez.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
include(InstallRequiredSystemLibraries)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "AppPulse")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "AppPulse-${PROJECT_VERSION}-win64")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)   # zip açılınca tek bir "AppPulse-..." klasörü çıksın
include(CPack)
