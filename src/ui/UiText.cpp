#include "ui/UiText.h"

#include <QLocale>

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

QString formatTl(double value)
{
    return formatNumber(value, 0) + QStringLiteral(" TL");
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
    using application::PaybackKind;
    switch (p.kind) {
    case PaybackKind::Immediate:          return QStringLiteral("hemen");
    case PaybackKind::Months:             return formatNumber(p.months, 1) + QStringLiteral(" ay");
    case PaybackKind::LongerThanTenYears: return QStringLiteral("10 yıldan uzun");
    case PaybackKind::Never:              return QStringLiteral("geri ödenmez");
    }
    return QStringLiteral("?");
}

QString rootCauseLabel(RootCause cause)
{
    switch (cause) {
    case RootCause::TeknikHata:       return QStringLiteral("Teknik hata");
    case RootCause::KullanimZorlugu:  return QStringLiteral("Kullanım zorluğu");
    case RootCause::EgitimEksigi:     return QStringLiteral("Eğitim eksiği");
    case RootCause::SurecUyumsuzlugu: return QStringLiteral("Süreç uyumsuzluğu");
    }
    return QStringLiteral("?");
}

QString dataSourceLabel(DataSource source)
{
    switch (source) {
    case DataSource::Otomatik:         return QStringLiteral("Otomatik ölçüm");
    case DataSource::CalisanBildirimi: return QStringLiteral("Çalışan bildirimi");
    case DataSource::YoneticiTahmini:  return QStringLiteral("Yönetici tahmini");
    case DataSource::Dogrulanmis:      return QStringLiteral("Doğrulanmış");
    }
    return QStringLiteral("?");
}

} // namespace apppulse::ui
