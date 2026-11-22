# =============================================================================
# apppulse_ui - Qt Widgets paneli (çalıştırılabilir program)
# =============================================================================
# BAĞIMLILIK KURALI (Bölüm 5): ui, application'ı kullanır. Qt YALNIZCA bu
# klasörde kullanılır; domain/application/infrastructure Qt'den habersizdir.
# Somut altyapı sınıfları (SQLite, simülatör) yalnızca main.cpp'de
# (kompozisyon kökü) oluşturulur; pencere sınıfı yalnızca arayüzleri görür.

# AUTOMOC: Qt'nin "meta-object compiler"ı (moc), Q_OBJECT içeren sınıflar için
# ek C++ kodu üretir (sinyal/slot altyapısı). CMake bunu otomatik çalıştırır.
# WIN32: Program açılınca arkada siyah konsol penceresi açılmasın.
add_executable(apppulse_ui WIN32
    main.cpp
    MainWindow.h
    MainWindow.cpp
    UiText.h
    UiText.cpp
    ChartWidget.h
    ChartWidget.cpp
    RankedBarChart.h
    RankedBarChart.cpp
    DivergingRangeChart.h
    DivergingRangeChart.cpp
    WeeklyTrendChart.h
    WeeklyTrendChart.cpp
    EmployeeEscapeDialog.h
    EmployeeEscapeDialog.cpp
    IDashboardView.h
    UiWidgets.h
    UiWidgets.cpp
    IssuesTab.h
    IssuesTab.cpp
    NetBenefitTab.h
    NetBenefitTab.cpp
    RootCauseTab.h
    RootCauseTab.cpp
    ImpactTab.h
    ImpactTab.cpp
    EscapeTab.h
    EscapeTab.cpp
    SummaryCards.h
    SummaryCards.cpp
    PriorityTable.h
    PriorityTable.cpp
    AssumptionsPanel.h
    AssumptionsPanel.cpp
)
set_target_properties(apppulse_ui PROPERTIES AUTOMOC ON)

target_link_libraries(apppulse_ui PRIVATE
    apppulse_core
    apppulse_compile_options
    Qt6::Widgets
)

target_compile_definitions(apppulse_ui PRIVATE
    APPPULSE_SCHEMA_PATH="${PROJECT_SOURCE_DIR}/data/schema.sql")

# --- windeployqt: Qt DLL'lerini programın yanına kopyala --------------------------
# Windows'ta program, ihtiyaç duyduğu DLL'leri kendi klasöründe (ya da PATH'te) arar.
# windeployqt, Qt'nin bu iş için verdiği araçtır: derlemeden sonra gerekli Qt
# DLL'lerini ve eklentilerini (platform eklentisi vb.) exe'nin yanına koyar.
# Böylece program Qt'yi PATH'e eklemeden doğrudan çalışır.
find_program(APPPULSE_WINDEPLOYQT windeployqt HINTS "${QT6_INSTALL_PREFIX}/bin" "${APPPULSE_QT_DIR}/bin")
if(APPPULSE_WINDEPLOYQT)
    add_custom_command(TARGET apppulse_ui POST_BUILD
        # --no-compiler-runtime: Visual C++ çalışma zamanı DLL'leri Visual Studio ile
        # zaten kurulu; windeployqt'nin onları aramasına gerek yok.
        COMMAND "${APPPULSE_WINDEPLOYQT}" --no-translations --no-system-d3d-compiler --no-opengl-sw
                --no-compiler-runtime "$<TARGET_FILE:apppulse_ui>"
        COMMENT "windeployqt: Qt DLL'leri apppulse_ui yanına kopyalanıyor"
        VERBATIM)
else()
    message(WARNING "windeployqt bulunamadı; panel çalışırken Qt DLL'lerini bulamayabilir")
endif()
