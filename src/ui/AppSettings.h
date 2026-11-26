#pragma once
// -----------------------------------------------------------------------------
// AppSettings - Kullanıcının panel tercihleri (Tampon 21e)
// -----------------------------------------------------------------------------
// Dil, tema (açık/koyu), vurgu rengi, yazı boyutu, para birimi simgesi, Genel bakışta gizlenen kartlar ve
// en son bakılan veri kaynağı. %APPDATA%\AppPulse\Panel.ini dosyasında (QSettings, INI biçimi): okunabilir,
// silinirse varsayılanlara dönülür. Varsayımlardan (saatlik maliyet vb.) AYRI: onlar kuruma ait ve veritabanında;
// bunlar kişinin ekran tercihi.

#include <QColor>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace apppulse::ui {

struct AppSettings {
    QString language = QStringLiteral("tr");   // ISO 639-1 (tr, en, de, ...)
    bool dark = false;
    QColor accent = QColor(0x6c, 0x5c, 0xe7);
    int fontPx = 13;
    QString currency = QStringLiteral("TL");   // yalnızca simge: kur çevrimi YAPILMAZ
    QStringList hiddenCards;                   // Genel bakış kart kimlikleri (OverviewPage::kCardIds)
    std::optional<std::int64_t> lastSource;    // en son gösterilen kurum (açılışta ona dönülür)

    static AppSettings load();
    void save() const;
};

} // namespace apppulse::ui
