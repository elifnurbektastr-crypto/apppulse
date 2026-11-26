#include "ui/Languages.h"

#include "ui/Translate.h"

namespace apppulse::ui {

std::vector<LanguageInfo> availableLanguages()
{
    // Kendi dillerinde adları: kullanıcı dili bilmese de kendi dilini tanır.
    return {
        {QStringLiteral("tr"), QStringLiteral("Türkçe"), false},
        {QStringLiteral("en"), QStringLiteral("English"), false},
        {QStringLiteral("de"), QStringLiteral("Deutsch"), false},
        {QStringLiteral("fr"), QStringLiteral("Français"), false},
        {QStringLiteral("es"), QStringLiteral("Español"), false},
        {QStringLiteral("it"), QStringLiteral("Italiano"), false},
        {QStringLiteral("pt"), QStringLiteral("Português"), false},
        {QStringLiteral("ru"), QStringLiteral("Русский"), false},
        {QStringLiteral("ar"), QStringLiteral("العربية"), true},
        {QStringLiteral("zh"), QStringLiteral("简体中文"), false},
        {QStringLiteral("ja"), QStringLiteral("日本語"), false},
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
