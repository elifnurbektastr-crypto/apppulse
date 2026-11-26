#include "ui/Languages.h"

namespace apppulse::ui {

std::vector<LanguageInfo> availableLanguages()
{
    // Tampon 21e-2'de diğer diller eklenecek (çeviri dosyalarıyla birlikte).
    return {
        {QStringLiteral("tr"), QStringLiteral("Türkçe"), false},
    };
}

const LanguageInfo* findLanguage(const QString& code)
{
    static const std::vector<LanguageInfo> languages = availableLanguages();
    for (const LanguageInfo& language : languages) {
        if (language.code == code) {
            return &language;
        }
    }
    return nullptr;
}

} // namespace apppulse::ui
