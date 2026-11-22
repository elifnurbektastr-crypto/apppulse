# =============================================================================
# apppulse_domain - saf C++ iş kuralları kütüphanesi
# =============================================================================
# Neden statik kütüphane (STATIC)?
#   Domain kodu hem test programına hem ileride UI programına bağlanacak.
#   Kodu bir kez derleyip ikisine de bağlarız. Statik kütüphane, programın içine
#   gömülür; ayrıca .dll dağıtmak gerekmez (prototip için en basiti).
#   Alternatif: SHARED (.dll). Windows'ta dışa aktarma (__declspec) uğraşı getirir,
#   bu projede bir kazancı yok.
#
# BAĞIMLILIK KURALI: Bu dosyada target_link_libraries ile Qt veya SQLite
# EKLENMEZ. Domain hiçbir şeye bağımlı değildir (PROJE_OZETI.md, Bölüm 5).

add_library(apppulse_domain STATIC
    ProjectInfo.h
    ProjectInfo.cpp
    DomainError.h
    Enums.h
    Enums.cpp
    DateTime.h
    DateTime.cpp
    Assumptions.h
    Assumptions.cpp
    Validation.h
    Validation.cpp
    UsageEvent.h
    UsageEvent.cpp
    FrictionEvent.h
    FrictionEvent.cpp
    WorkaroundEvent.h
    WorkaroundEvent.cpp
    TaskAttempt.h
    TaskAttempt.cpp
    Issue.h
    Issue.cpp
    ITaskAttemptRepository.h
    Organization.h
    Organization.cpp
    Application.h
    Application.cpp
    Module.h
    Module.cpp
    IStructureRepository.h
    IIssueRepository.h
    IAssumptionsRepository.h
    TaskBaseline.h
    TaskBaseline.cpp
    ITaskBaselineRepository.h
    IEventSourceAdapter.h
    Intervention.h
    Intervention.cpp
    IInterventionRepository.h
    EscapeCheck.h
    EscapeCheck.cpp
    IEscapeCheckRepository.h
)

# PUBLIC: Bu kütüphaneyi kullanan herkes (testler, ileride core ve ui) de
# src/ klasörünü include yolu olarak alır. Böylece her yerde
#   #include "domain/ProjectInfo.h"
# şeklinde, katman adıyla birlikte yazarız. Hangi katmandan neyi aldığımız
# include satırından okunabilir; bağımlılık kuralını göz kontrolüyle denetleriz.
target_include_directories(apppulse_domain PUBLIC ${PROJECT_SOURCE_DIR}/src)

# Uyarı/UTF-8 ayarları (kök CMakeLists.txt'teki apppulse_compile_options).
# PRIVATE: Ayarlar yalnızca domain'in kendi derlemesine uygulanır, kullananlara geçmez.
target_link_libraries(apppulse_domain PRIVATE apppulse_compile_options)

# Sürüm bilgisini CMake'ten (project(... VERSION 0.1.0)) koda aktarıyoruz.
# Neden? Sürüm tek bir yerde yazılı kalsın; iki yerde elle tutulursa zamanla tutarsızlaşır.
target_compile_definitions(apppulse_domain PRIVATE
    APPPULSE_VERSION="${PROJECT_VERSION}")
