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
    Theme.h
    Theme.cpp
    Sparkline.h
    Sparkline.cpp
    AreaTrendChart.h
    AreaTrendChart.cpp
    DonutChart.h
    DonutChart.cpp
    OverviewPage.h
    OverviewPage.cpp
    BudgetPage.h
    BudgetPage.cpp
    AppSettings.h
    AppSettings.cpp
    Languages.h
    Languages.cpp
    SettingsPage.h
    SettingsPage.cpp
    ManagerReport.h
    ManagerReport.cpp
    PriorityTable.h
    PriorityTable.cpp
    AssumptionsPanel.h
    AssumptionsPanel.cpp
    PlacesTab.h
    PlacesTab.cpp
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

# --- Tampon 18a: Dağıtım paketi (başka bilgisayarda kurulumsuz çalışan klasör / zip) -------
# Kullanım (Release!):  cmake --build build --config Release
#                       cpack --config build/CPackConfig.cmake -C Release   -> AppPulse-<sürüm>-win64.zip
# Neden Release? Debug derleme Visual Studio'nun hata ayıklama DLL'lerine bağlıdır; onlar başka
# bilgisayara dağıtılamaz (yalnızca Visual Studio kuruluysa vardır).
# Klasör düzeni:  apppulse_ui.exe, Qt DLL'leri, VC++ çalışma zamanı DLL'leri, data/schema.sql,
#                 data/import/ornek, data/import/kabul_testi, BENIOKU.txt
install(TARGETS apppulse_ui RUNTIME DESTINATION .)
install(FILES "${PROJECT_SOURCE_DIR}/data/schema.sql" DESTINATION data)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/import/ornek" "${PROJECT_SOURCE_DIR}/data/import/kabul_testi"
                  "${PROJECT_SOURCE_DIR}/data/import/ajan_ornek"
        DESTINATION data/import)
install(FILES "${PROJECT_SOURCE_DIR}/packaging/BENIOKU.txt" DESTINATION .)
if(APPPULSE_WINDEPLOYQT)
    # Kurulum (paketleme) anında, PAKETTEKİ exe'nin yanına Qt DLL'lerini koy. \${...}: değişken
    # yapılandırmada değil kurulum anında çözülsün (CPack geçici bir klasöre kurar).
    install(CODE "execute_process(COMMAND \"${APPPULSE_WINDEPLOYQT}\" --release --no-translations
                  --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime
                  \"\${CMAKE_INSTALL_PREFIX}/apppulse_ui.exe\" COMMAND_ERROR_IS_FATAL ANY)")
endif()

# Tampon 21e-2: Çeviriler. translations/apppulse_<kod>.ts (tools/ceviri.py üretir) -> .qm. Program açılışta
# <exe klasörü>/translations/apppulse_<kod>.qm dosyasını yükler; yoksa Türkçe (kaynak dil) görünür.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
file(GLOB APPPULSE_TS_FILES "${PROJECT_SOURCE_DIR}/translations/apppulse_*.ts")
if(APPPULSE_TS_FILES)
    qt_add_lrelease(apppulse_ui TS_FILES ${APPPULSE_TS_FILES} QM_FILES_OUTPUT_VARIABLE APPPULSE_QM_FILES)
    add_custom_command(TARGET apppulse_ui POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:apppulse_ui>/translations"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${APPPULSE_QM_FILES} "$<TARGET_FILE_DIR:apppulse_ui>/translations"
        COMMENT "Çeviri dosyaları (.qm) programın yanına kopyalanıyor")
    install(FILES ${APPPULSE_QM_FILES} DESTINATION translations)
endif()
