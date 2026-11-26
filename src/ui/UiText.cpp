#include "ui/UiText.h"

#include "ui/Translate.h"

#include "application/DisplayNames.h"

#include <QDate>
#include <QLocale>

#include <cmath>

namespace apppulse::ui {

using namespace apppulse::domain;

namespace {

QLocale& localeStorage()
{
    static QLocale locale(QLocale::Turkish, QLocale::Turkey);
    return locale;
}

QString& languageStorage()
{
    static QString code = QStringLiteral("tr");
    return code;
}

const QLocale& turkish()   // (adı tarihsel: artık seçilen dilin yerel ayarı)
{
    return localeStorage();
}

} // namespace (anonim)

void setUiLanguage(const QString& code)
{
    languageStorage() = code;
    localeStorage() = code == QStringLiteral("tr") ? QLocale(QLocale::Turkish, QLocale::Turkey) : QLocale(code);
}

const QLocale& uiLocale()
{
    return localeStorage();
}

QString monthYear(int year, int month)
{
    return localeStorage().standaloneMonthName(month) + QLatin1Char(' ') + QString::number(year);
}

QString toQString(const std::string& utf8)
{
    // Projedeki tüm std::string'ler UTF-8; QString'e doğru kodlamayla çeviriyoruz.
    return QString::fromStdString(utf8);
}

QString formatNumber(double value, int decimals)
{
    return turkish().toString(value, 'f', decimals);
}

namespace {
QString& currencyStorage()
{
    static QString symbol = QStringLiteral("TL");
    return symbol;
}
} // namespace

void setCurrencySymbol(const QString& symbol)
{
    currencyStorage() = symbol.isEmpty() ? QStringLiteral("TL") : symbol;
}

const QString& currencySymbol()
{
    return currencyStorage();
}

QString formatTl(double value)
{
    // "TL" ve "£" gibi simgeler sayıdan sonra boşlukla yazılır (Türkçe yazım); hepsi için aynı kural.
    return formatNumber(value, 0) + QLatin1Char(' ') + currencySymbol();
}

QString formatCompactTl(double value)
{
    const double magnitude = std::abs(value);
    if (magnitude >= 1e6) {
        return formatNumber(value / 1e6, 1) + T(" mn");
    }
    if (magnitude >= 1e3) {
        return formatNumber(value / 1e3, magnitude < 1e4 ? 1 : 0) + T(" bin");
    }
    return formatNumber(value, 0);
}

QString formatPercent(std::optional<double> ratio, int decimals)
{
    if (!ratio.has_value()) {
        return QStringLiteral("—");   // tanımsız (örn. hiç kayıp yok): 0 göstermek yanıltırdı
    }
    // Türkçede yüzde işareti önde (%83); diğer dillerde sonda (83%).
    const QString number = formatNumber(*ratio * 100.0, decimals);
    return languageStorage() == QStringLiteral("tr") ? QStringLiteral("%") + number : number + QStringLiteral("%");
}

std::optional<double> parseAmount(const QString& text, bool& ok)
{
    const QString trimmed = text.trimmed();
    ok = true;
    if (trimmed.isEmpty()) {
        return std::nullopt;   // boş = "bilinmiyor"
    }
    // Önce Türkçe biçim (nokta binlik, virgül ondalık), olmazsa düz sayı ("2500000.5").
    double value = turkish().toDouble(trimmed, &ok);
    if (!ok) {
        value = QLocale::c().toDouble(trimmed, &ok);
    }
    return ok ? std::optional<double>(value) : std::nullopt;
}

QString formatDate(const DateTime& value)
{
    // DateTime ISO metni "YYYY-MM-DDTHH:MM:SS" -> "DD.MM.YYYY"
    const QString iso = toQString(value.toString());
    if (languageStorage() == QStringLiteral("tr")) {
        return iso.mid(8, 2) + '.' + iso.mid(5, 2) + '.' + iso.left(4);
    }
    // Diğer dillerde yerel kısa tarih, yıl dört haneli.
    const QDate date = QDate::fromString(iso.left(10), Qt::ISODate);
    QString format = localeStorage().dateFormat(QLocale::ShortFormat);
    if (!format.contains(QStringLiteral("yyyy"))) {
        format.replace(QStringLiteral("yy"), QStringLiteral("yyyy"));
    }
    return localeStorage().toString(date, format);
}

QString formatDayMonth(const DateTime& value)
{
    const QString iso = toQString(value.toString());
    if (languageStorage() == QStringLiteral("tr")) {
        return iso.mid(8, 2) + '.' + iso.mid(5, 2);
    }
    // Yerel kısa tarih biçiminden yıl kısmı çıkarılır (ör. "M/d/yy" -> "M/d", "dd.MM.yy" -> "dd.MM").
    QString format = localeStorage().dateFormat(QLocale::ShortFormat);
    format.remove(QStringLiteral("yyyy")).remove(QStringLiteral("yy"));
    while (!format.isEmpty() && !format.front().isLetter()) {
        format.remove(0, 1);
    }
    while (!format.isEmpty() && !format.back().isLetter()) {
        format.chop(1);
    }
    return localeStorage().toString(QDate::fromString(iso.left(10), Qt::ISODate), format);
}

QString formatPayback(const application::Payback& p)
{
    if (p.kind == application::PaybackKind::Months) {
        return T("%1 ay").arg(formatNumber(p.months, 1));
    }
    return trApp(application::paybackKindName(p.kind));
}

// Adlar application/DisplayNames'te (CSV raporu da kullanır); burada yalnızca QString'e çevrilir.
QString rootCauseLabel(RootCause cause)
{
    return trApp(application::rootCauseName(cause));
}

QString dataSourceLabel(DataSource source)
{
    return trApp(application::dataSourceName(source));
}

} // namespace apppulse::ui
