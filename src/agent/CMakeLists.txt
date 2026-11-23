# =============================================================================
# apppulse_agent - ölçüm ajanı (Tampon 18c; Qt tepsi uygulaması + Windows API)
# =============================================================================
# Kayıt mantığı (kurallar, kayıt çekirdeği, olay günlüğü) Qt'siz ve platformdan bağımsız:
# infrastructure/ActivityRules, ActivityRecorder, ActivityLog (testli). Burada yalnızca
# Windows'a bağlı pencere okuma (WindowsProbe) ve görünür tepsi uygulaması (AgentTray) var.

add_executable(apppulse_agent WIN32
    main.cpp
    AgentTray.h
    AgentTray.cpp
    WindowsProbe.h
    WindowsProbe.cpp
)
set_target_properties(apppulse_agent PROPERTIES AUTOMOC ON)
target_include_directories(apppulse_agent PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(apppulse_agent PRIVATE
    apppulse_core
    apppulse_compile_options
    Qt6::Widgets
    user32      # GetForegroundWindow, GetWindowTextW, GetLastInputInfo
)

# Geliştirme: Örnek kurallar programın yanına (ajan, ayar yoksa yanındaki kurallar.csv'yi okur).
add_custom_command(TARGET apppulse_agent POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/packaging/kurallar.csv"
            "$<TARGET_FILE_DIR:apppulse_agent>/kurallar.csv"
    VERBATIM)

find_program(APPPULSE_AGENT_WINDEPLOYQT windeployqt HINTS "${QT6_INSTALL_PREFIX}/bin" "${APPPULSE_QT_DIR}/bin")
if(APPPULSE_AGENT_WINDEPLOYQT)
    add_custom_command(TARGET apppulse_agent POST_BUILD
        COMMAND "${APPPULSE_AGENT_WINDEPLOYQT}" --no-translations --no-system-d3d-compiler --no-opengl-sw
                --no-compiler-runtime "$<TARGET_FILE:apppulse_agent>"
        VERBATIM)
    # Paket (18a): ajan panelle aynı klasörde; Qt DLL'leri ortak.
    install(TARGETS apppulse_agent RUNTIME DESTINATION .)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/kurallar.csv" DESTINATION .)
    install(CODE "execute_process(COMMAND \"${APPPULSE_AGENT_WINDEPLOYQT}\" --release --no-translations
                  --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime
                  \"\${CMAKE_INSTALL_PREFIX}/apppulse_agent.exe\" COMMAND_ERROR_IS_FATAL ANY)")
endif()
