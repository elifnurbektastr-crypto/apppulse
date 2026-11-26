#include "ui/Languages.h"

#include "ui/Translate.h"

namespace apppulse::ui {

std::vector<LanguageInfo> availableLanguages()
{
    // Kendi dillerinde adları: kullanıcı dili bilmese de kendi dilini tanır.
    return {
        {QStringLiteral("tr"), QStringLiteral("Türkçe"), false},
        {QStringLiteral("en"), QStringLiteral("English"), false},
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
