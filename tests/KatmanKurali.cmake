# =============================================================================
# Katman kuralı denetimi (README, "Bağımlılık kuralı")
# =============================================================================
# Bütün başlıklar aynı src/ kökünden bulunur; bu yüzden application'daki bir dosyanın
# "infrastructure/..." başlığını içermesi derleyiciye görünmez. Bu betik #include
# satırlarını tarar ve iç katmanın dış katmanı görmesini yasaklar:
#   domain      -> application, infrastructure, ui, agent, Qt, SQLite yasak
#   application -> infrastructure, ui, agent, Qt, SQLite yasak
# İki yerde çalışır: yapılandırmada (src/CMakeLists.txt, include) ve ctest'te
# ("KatmanKurali" testi: cmake -DKATMAN_KOK=<proje> -P KatmanKurali.cmake).

if(NOT DEFINED KATMAN_KOK)
    set(KATMAN_KOK "${PROJECT_SOURCE_DIR}")
endif()

set(_katman_ihlaller "")

function(_katman_denetle katman)
    set(yasaklar ${ARGN})
    file(GLOB_RECURSE dosyalar "${KATMAN_KOK}/src/${katman}/*.h" "${KATMAN_KOK}/src/${katman}/*.cpp")
    foreach(dosya IN LISTS dosyalar)
        file(STRINGS "${dosya}" satirlar REGEX "^[ \t]*#[ \t]*include")
        foreach(satir IN LISTS satirlar)
            foreach(yasak IN LISTS yasaklar)
                if(satir MATCHES "${yasak}")
                    file(RELATIVE_PATH goreli "${KATMAN_KOK}" "${dosya}")
                    list(APPEND _katman_ihlaller "${goreli}: ${satir}")
                endif()
            endforeach()
        endforeach()
    endforeach()
    set(_katman_ihlaller "${_katman_ihlaller}" PARENT_SCOPE)
endfunction()

set(_dis_katmanlar "\"infrastructure/" "\"ui/" "\"agent/" "<Q[A-Za-z]" "sqlite3\.h")
_katman_denetle(domain "\"application/" ${_dis_katmanlar})
_katman_denetle(application ${_dis_katmanlar})

if(_katman_ihlaller)
    list(JOIN _katman_ihlaller "\n  " _liste)
    message(FATAL_ERROR "Katman kuralı ihlali (iç katman dış katmanı görüyor):\n  ${_liste}")
endif()
