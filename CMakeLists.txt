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

project(AppPulse
    VERSION 0.1.0
    DESCRIPTION "Yazilim yatiriminin neden karsiligini vermedigini olcen karar destek platformu"
    LANGUAGES CXX)

# --- C++ standardı -----------------------------------------------------------
# Neden C++17? std::optional, std::string_view, yapılandırılmış bağlama
# (auto [a, b] = ...) gibi işimize yarayacak özellikler var ve tüm derleyiciler
# tam destekliyor. C++20 de olurdu ama gerek yok; proje özeti C++17 diyor.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)   # Desteklenmiyorsa sessizce eski standarda düşme, hata ver.
set(CMAKE_CXX_EXTENSIONS OFF)         # Derleyiciye özel uzantılar yerine standart C++.

# --- Derleyici ayarları ----------------------------------------------------------
if(MSVC)
    # /utf-8: Kaynak dosyalar UTF-8. Bu olmadan MSVC Türkçe karakterli
    #         yorumları/metinleri yanlış okuyabilir (ğ, ş, İ bozulur).
    # /W4:    Yüksek uyarı seviyesi; hataları erken yakalamak için.
    # /permissive-: Standarda sıkı uyum.
    add_compile_options(/utf-8 /W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# --- Alt klasörler ------------------------------------------------------------
# Her katmanın kendi CMakeLists.txt dosyası var. Neden tek dosya değil?
# Katmanlar büyüdükçe tek dosya okunmaz hale gelir; ayrıca bağımlılık kuralını
# (domain hiçbir şeye bağlı değil) her katmanın kendi dosyasında açıkça görürüz.
add_subdirectory(src/domain)

# Testler isteğe bağlı: -DAPPPULSE_BUILD_TESTS=OFF ile kapatılabilir.
option(APPPULSE_BUILD_TESTS "GoogleTest birim testlerini derle" ON)
if(APPPULSE_BUILD_TESTS)
    enable_testing()          # 'ctest' komutunun testleri bulmasını sağlar.
    add_subdirectory(tests)
endif()

# Sonraki adımlarda eklenecek (şimdilik bilerek yok):
#   add_subdirectory(src/application)     -> apppulse_core'un parçası
#   add_subdirectory(src/infrastructure)  -> SQLite, simülatör
#   add_subdirectory(src/ui)              -> Qt paneli (apppulse_ui)
