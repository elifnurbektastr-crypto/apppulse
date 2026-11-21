#include "domain/ProjectInfo.h"

// .h / .cpp ayrımı neden?
//   .h  = "ne yapılabilir" (bildirim). Başka dosyalar bunu #include eder.
//   .cpp = "nasıl yapılır" (tanım). Yalnızca bir kez derlenir.
// Böylece .cpp içini değiştirdiğimizde onu kullanan tüm dosyalar yeniden
// derlenmez; ayrıca kullanıcı yalnızca arayüzü görür.

namespace apppulse::domain {

std::string projectName()
{
    return "AppPulse";
}

std::string projectVersion()
{
    // APPPULSE_VERSION, src/domain/CMakeLists.txt içinde CMake tarafından tanımlanır.
    return APPPULSE_VERSION;
}

} // namespace apppulse::domain
