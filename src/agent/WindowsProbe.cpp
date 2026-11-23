#include "agent/WindowsProbe.h"

#ifndef NOMINMAX
#define NOMINMAX   // windows.h'nin min/max makroları std::min/max ile çakışmasın
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <QDateTime>

#include <string>

namespace apppulse::agent {

namespace {

// Windows geniş karakter (UTF-16) metni -> UTF-8 (projenin her yerinde metin UTF-8).
std::string toUtf8(const wchar_t* text, int length)
{
    if (length <= 0) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, length, out.data(), size, nullptr, nullptr);
    return out;
}

domain::DateTime now()
{
    const QDateTime t = QDateTime::currentDateTime();
    return domain::DateTime(t.date().year(), t.date().month(), t.date().day(), t.time().hour(), t.time().minute(),
                            t.time().second());
}

double idleSeconds()
{
    LASTINPUTINFO info{};
    info.cbSize = sizeof(info);
    if (!GetLastInputInfo(&info)) {
        return 0.0;
    }
    return static_cast<double>(GetTickCount() - info.dwTime) / 1000.0;   // tick farkı taşmaya dayanıklı
}

} // namespace (anonim)

infrastructure::WindowSample sampleForegroundWindow()
{
    infrastructure::WindowSample sample;
    sample.at = now();
    sample.idleSeconds = idleSeconds();

    const HWND window = GetForegroundWindow();
    if (window == nullptr) {
        return sample;   // kilit ekranı vb.: uygulama yok -> DIGER
    }
    wchar_t title[512] = {};
    const int titleLength = GetWindowTextW(window, title, static_cast<int>(std::size(title)));
    sample.title = toUtf8(title, titleLength);

    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId)) {
        wchar_t path[MAX_PATH] = {};
        DWORD length = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, path, &length)) {
            const std::wstring full(path, length);
            const std::size_t slash = full.find_last_of(L"\\/");
            const std::wstring exe = slash == std::wstring::npos ? full : full.substr(slash + 1);
            sample.application = toUtf8(exe.c_str(), static_cast<int>(exe.size()));   // yalnızca "erp.exe"
        }
        CloseHandle(process);
    }
    return sample;
}

} // namespace apppulse::agent
