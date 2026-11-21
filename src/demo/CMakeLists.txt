# =============================================================================
# apppulse_demo - konsol demo programı (onaylanan karar 4, adım 6)
# =============================================================================
# Demo veritabanını kurar ve her modül için kayıp raporu + öncelik listesini
# metin olarak yazdırır. Qt kurulmadan önce tüm sistemi uçtan uca çalıştırmak
# ve paneldeki rakamları önceden doğrulamak için.
#
# Kullanım:  apppulse_demo [veritabani_yolu] [tohum]
#            (varsayılan: apppulse_demo.db, 42)

add_executable(apppulse_demo main.cpp)
target_link_libraries(apppulse_demo PRIVATE apppulse_core apppulse_compile_options)

# Şema dosyasının yolu derleme zamanında verilir (prototip için yeterli; dağıtılan
# bir üründe şema programın içine gömülürdü).
target_compile_definitions(apppulse_demo PRIVATE
    APPPULSE_SCHEMA_PATH="${PROJECT_SOURCE_DIR}/data/schema.sql")
