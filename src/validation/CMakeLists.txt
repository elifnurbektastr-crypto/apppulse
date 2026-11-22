# =============================================================================
# Doğrulama deneyi (Tampon 11) - docs/DOGRULAMA.md
# =============================================================================
#   apppulse_validation_lib  senaryo üreticisi + çalıştırıcı (ürün kodu DEĞİL, deney kodu)
#   apppulse_validation      konsol programı: sonuçları yazdırır
# Testler (tests/validation) aynı kütüphaneyi kullanır: bulgular testlerle sabitlenir.

add_library(apppulse_validation_lib STATIC
    ValidationScenarios.h
    ValidationScenarios.cpp
)
target_link_libraries(apppulse_validation_lib
    PUBLIC  apppulse_core
    PRIVATE apppulse_compile_options)

add_executable(apppulse_validation main.cpp)
target_link_libraries(apppulse_validation PRIVATE apppulse_validation_lib apppulse_compile_options)
target_compile_definitions(apppulse_validation PRIVATE
    APPPULSE_SCHEMA_PATH="${PROJECT_SOURCE_DIR}/data/schema.sql")
