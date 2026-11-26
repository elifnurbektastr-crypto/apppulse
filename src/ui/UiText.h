#pragma once
// -----------------------------------------------------------------------------
// UiText - panelde gösterilen metinlerin biçimlendirilmesi (Türkçe)
// -----------------------------------------------------------------------------
// Sayılar QLocale(Türkçe) ile biçimlenir: 273932.4 -> "273.932 TL".
// Enum'ların ekran adlarının kendisi application/DisplayNames'te (CSV raporu da
// kullanır); buradaki fonksiyonlar onları QString'e çevirir.

#include "application/Payback.h"

#include "ui/Translate.h"
#include "domain/DateTime.h"
#include "domain/Enums.h"

#include <QLocale>
#include <QString>

#include <optional>
#include <string>

namespace apppulse::ui {

QString toQString(const std::string& utf8);

// Tampon 21e-2: Arayüz dili (sayı, tarih, yüzde ve ay adları bu dile göre). Açılışta bir kez.
void setUiLanguage(const QString& code);
const QLocale& uiLocale();
QString monthYear(int year, int month);   // "Kasım 2026" / "November 2026"          // std::string (UTF-8) -> QString

// Tampon 21e: Para birimi simgesi (ayarlardan; varsayılan "TL"). Yalnızca simge: kur çevrimi yapılmaz.
void setCurrencySymbol(const QString& symbol);
const QString& currencySymbol();
QString formatTl(double value);                        // "273.932 TL"
QString formatCompactTl(double value);                 // Tampon 19a: eksen/kart için kısa: "274 bin", "1,2 mn"
QString formatNumber(double value, int decimals);      // "1,33"
QString formatPercent(std::optional<double> ratio, int decimals = 0);   // 0,83 -> "%83"; boşsa "—"

// Kullanıcının yazdığı tutarı okur ("2.500.000", "2500000", "1.250,5"). Boş metin ->
// boş optional ("bilinmiyor"). Sayı değilse ok = false.
std::optional<double> parseAmount(const QString& text, bool& ok);
QString formatDate(const domain::DateTime& value);
QString formatDayMonth(const domain::DateTime& value);   // Tampon 21e-2: grafik ekseni, yılsız ("09.11" / "11/9")     // "01.11.2026"
QString formatPayback(const application::Payback& p);  // "9,1 ay", "hemen", "10 yıldan uzun", "geri ödenmez"

QString rootCauseLabel(domain::RootCause cause);       // "Teknik hata"
QString dataSourceLabel(domain::DataSource source);    // "Çalışan bildirimi"

} // namespace apppulse::ui
