#include "ui/AppSettings.h"

#include <QSettings>

#include <algorithm>

namespace apppulse::ui {

namespace {

QSettings store()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("AppPulse"), QStringLiteral("Panel"));
}

} // namespace

AppSettings AppSettings::load()
{
    const QSettings s = store();
    AppSettings a;
    a.language = s.value(QStringLiteral("dil"), a.language).toString();
    a.dark = s.value(QStringLiteral("tema"), QStringLiteral("acik")).toString() == QStringLiteral("koyu");
    const QColor accent(s.value(QStringLiteral("vurgu"), a.accent.name()).toString());
    if (accent.isValid()) {
        a.accent = accent;
    }
    a.fontPx = std::clamp(s.value(QStringLiteral("yazi"), a.fontPx).toInt(), 11, 18);   // bozuk değer ekranı bozmasın
    a.currency = s.value(QStringLiteral("para"), a.currency).toString();
    a.hiddenCards = s.value(QStringLiteral("gizli_kartlar")).toStringList();
    if (s.contains(QStringLiteral("son_kaynak"))) {
        a.lastSource = s.value(QStringLiteral("son_kaynak")).toLongLong();
    }
    return a;
}

void AppSettings::save() const
{
    QSettings s = store();
    s.setValue(QStringLiteral("dil"), language);
    s.setValue(QStringLiteral("tema"), dark ? QStringLiteral("koyu") : QStringLiteral("acik"));
    s.setValue(QStringLiteral("vurgu"), accent.name());
    s.setValue(QStringLiteral("yazi"), fontPx);
    s.setValue(QStringLiteral("para"), currency);
    s.setValue(QStringLiteral("gizli_kartlar"), hiddenCards);
    if (lastSource) {
        s.setValue(QStringLiteral("son_kaynak"), static_cast<qlonglong>(*lastSource));
    } else {
        s.remove(QStringLiteral("son_kaynak"));
    }
}

} // namespace apppulse::ui
