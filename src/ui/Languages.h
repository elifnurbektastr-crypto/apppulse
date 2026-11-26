#pragma once
// Languages - Panelin desteklediği diller (Tampon 21e). Çeviri dosyaları: translations/apppulse_<kod>.ts
// (derlenmiş .qm programın yanındaki translations/ klasöründe). Türkçe kaynak dildir (çeviri dosyası gerekmez).

#include <QString>

#include <vector>

namespace apppulse::ui {

struct LanguageInfo {
    QString code;          // ISO 639-1: "tr", "en", ...
    QString nativeName;    // kendi dilinde: "Türkçe", "English", "Deutsch" ...
    bool rightToLeft = false;   // Arapça: arayüz aynalanır
};

std::vector<LanguageInfo> availableLanguages();
const LanguageInfo* findLanguage(const QString& code);   // yoksa nullptr

} // namespace apppulse::ui
