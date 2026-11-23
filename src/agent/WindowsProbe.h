#pragma once
// -----------------------------------------------------------------------------
// WindowsProbe - önde olan pencereyi ve boşta kalma süresini okur (Tampon 18c, yalnızca Windows)
// -----------------------------------------------------------------------------
// Windows API (user32/kernel32): GetForegroundWindow, GetWindowTextW, QueryFullProcessImageNameW,
// GetLastInputInfo. Hiçbir şey kaydetmez; yalnızca o anki örneği döndürür. Örnek, kayıt
// çekirdeğine (ActivityRecorder) verilir; başlık orada kurallarla eşlenip atılır.
//
// Neden ayrı dosya? Windows'a bağlı tek yer burası. Çekirdek (kurallar, kayıt, dönüştürme)
// platformdan bağımsız ve Windows olmadan test ediliyor; ileride macOS/Linux için yalnızca bu
// dosyanın karşılığı yazılır.

#include "infrastructure/ActivityRecorder.h"

namespace apppulse::agent {

infrastructure::WindowSample sampleForegroundWindow();

} // namespace apppulse::agent
