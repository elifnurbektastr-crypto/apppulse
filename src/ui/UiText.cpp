#include "ui/UiText.h"

#include "application/DisplayNames.h"

#include <QLocale>

#include <cmath>

namespace apppulse::ui {

using namespace apppulse::domain;

namespace {

const QLocale& turkish()
{
    // static yerel değişken: İlk çağrıda bir kez oluşturulur, sonra hep aynısı kullanılır.
    static const QLocale locale(QLocale::Turkish, QLocale::Turkey);
    return locale;
}

} // namespace (anonim)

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
        return formatNumber(value / 1e6, 1) + QStringLiteral(" mn");
    }
    if (magnitude >= 1e3) {
        return formatNumber(value / 1e3, magnitude < 1e4 ? 1 : 0) + QStringLiteral(" bin");
    }
    return formatNumber(value, 0);
}

QString formatPercent(std::optional<double> ratio, int decimals)
{
    if (!ratio.has_value()) {
        return QStringLiteral("—");   // tanımsız (örn. hiç kayıp yok): 0 göstermek yanıltırdı
    }
    return QStringLiteral("%") + formatNumber(*ratio * 100.0, decimals);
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
    return iso.mid(8, 2) + '.' + iso.mid(5, 2) + '.' + iso.left(4);
}

QString formatPayback(const application::Payback& p)
{
    if (p.kind == application::PaybackKind::Months) {
        return formatNumber(p.months, 1) + QStringLiteral(" ay");
    }
    return toQString(application::paybackKindName(p.kind));
}

// Adlar application/DisplayNames'te (CSV raporu da kullanır); burada yalnızca QString'e çevrilir.
QString rootCauseLabel(RootCause cause)
{
    return toQString(application::rootCauseName(cause));
}

QString dataSourceLabel(DataSource source)
{
    return toQString(application::dataSourceName(source));
}

} // namespace apppulse::ui
