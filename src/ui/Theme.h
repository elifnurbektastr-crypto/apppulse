#pragma once
// -----------------------------------------------------------------------------
// Theme - Panelin tasarım dili (Tampon 19a; 21e: açık/koyu, vurgu rengi, yazı boyutu)
// -----------------------------------------------------------------------------
// Hocanın geri bildirimi: "Hiçbir yönetici bu kadar yazıyı okumaz." Bu yüzden ekran kartlardan
// oluşur: büyük rakam, küçük grafik, renkli etiket. Açıklamalar ⓘ ipuçlarında.
//
// Neden tek bir stil sayfası (QSS)? Renkler tek yerde. Grafikler QPainter ile çizildiği için QSS onlara
// ulaşmaz; onlar aynı renkleri buradaki değişkenlerden okur.
//
// Tampon 21e: Renkler artık SABİT DEĞİL: Program açılırken kullanıcının görünüm ayarı (applyAppearance)
// bunları bir kez ayarlar. Ayar değişince program yeniden başlatılır (bkz. SettingsPage): Açık pencerede her
// parçayı yeniden boyamak yerine en güvenilir yol (dil değişimi için de aynısı gerekir).

#include <QColor>
#include <QString>

class QFrame;
class QLabel;
class QVBoxLayout;
class QWidget;

namespace apppulse::ui {

namespace theme {
inline QColor kBackground{0xf4, 0xf5, 0xfa};
inline QColor kCard{0xff, 0xff, 0xff};
inline QColor kBorder{0xe8, 0xe9, 0xf1};
inline QColor kTrack{0xee, 0xf0, 0xf6};        // ilerleme çubuğu zemini, ızgara
inline QColor kNav{0x1f, 0x24, 0x40};
inline QColor kText{0x1c, 0x20, 0x33};
inline QColor kMuted{0x8a, 0x8f, 0xa3};
inline QColor kAccent{0x6c, 0x5c, 0xe7};       // ana seri, seçili menü (kullanıcı değiştirebilir)
inline QColor kAccentSoft{0xee, 0xec, 0xfd};
inline QColor kTeal{0x2b, 0xb3, 0xa3};
inline QColor kAmber{0xf4, 0xa6, 0x3b};
inline QColor kBlue{0x5b, 0x8d, 0xef};
inline QColor kGray{0xc9, 0xcc, 0xd8};         // belirsiz / veri yok
inline QColor kGood{0x1f, 0x9d, 0x6b};
inline QColor kGoodSoft{0xe3, 0xf6, 0xee};
inline QColor kBad{0xd6, 0x45, 0x45};
inline QColor kBadSoft{0xfd, 0xec, 0xec};
inline QColor kWarnSoft{0xfe, 0xf3, 0xe2};
inline QColor kResolved{0x9a, 0xd8, 0xbf};     // çözülmüş sorunlar dilimi
inline QColor kTealSoft{0xe2, 0xf6, 0xf3};

// Windows'un simge yazı tipi (Windows 10/11'de hazır gelir): menü ve kart simgeleri.
inline const QString kIconFont = QStringLiteral("Segoe MDL2 Assets");

struct Appearance {
    bool dark = false;
    QColor accent = QColor(0x6c, 0x5c, 0xe7);
    int fontPx = 13;   // temel yazı boyutu (piksel); başlıklar buna göre büyür
};

// Bütün renk değişkenlerini (ve grafik renklerini) görünüme göre ayarlar. Pencereler oluşmadan ÖNCE çağrılır.
void applyAppearance(const Appearance& appearance);
const Appearance& currentAppearance();

QString styleSheet();   // pencereye bir kez uygulanır (geçerli görünümle)
} // namespace theme

// Beyaz, yuvarlak köşeli kart: başlık + (varsa) ⓘ ipucu + gövde.
struct Card {
    QFrame* frame = nullptr;
    QVBoxLayout* body = nullptr;
    QLabel* title = nullptr;
    QLabel* info = nullptr;   // ⓘ (ipucu metni sonradan değiştirilebilir)
};
Card createCard(const QString& title, const QString& info = QString());

// Küçük renkli etiket ("▲ %12", "SİMÜLE VERİ"): yazı rengi + açık zemin.
QLabel* createChip(const QString& text, const QColor& foreground, const QColor& background);
void setChip(QLabel* chip, const QString& text, const QColor& foreground, const QColor& background);

// Simge yazı tipinden tek glif (ör. u"" ev) taşıyan yuvarlak rozet.
QLabel* createIconBadge(const QString& glyph, const QColor& foreground, const QColor& background);

// Gri, küçük açıklama yazısı için QSS (tema rengiyle).
QString mutedStyle(int extraPx = -1);

} // namespace apppulse::ui
