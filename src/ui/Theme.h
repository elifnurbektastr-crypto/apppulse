#pragma once
// -----------------------------------------------------------------------------
// Theme - Panelin tasarım dili (Tampon 19a)
// -----------------------------------------------------------------------------
// Hocanın geri bildirimi: "Hiçbir yönetici bu kadar yazıyı okumaz." Bu yüzden ekran kartlardan
// oluşur: büyük rakam, küçük grafik, renkli etiket. Açıklamalar ekrandan kalkar, kart başlığının
// yanındaki ⓘ işaretinin ipucuna taşınır (bilgi kaybolmaz, yalnızca istenince görünür).
//
// Neden tek bir stil sayfası (QSS)? Renkler tek yerde; her parçanın kendi setStyleSheet'i olsaydı
// tema değişikliği on dosyaya dağılırdı. Grafikler QPainter ile çizildiği için QSS onlara ulaşmaz;
// onlar aynı renkleri buradaki sabitlerden okur.

#include <QColor>
#include <QString>

class QFrame;
class QLabel;
class QVBoxLayout;
class QWidget;

namespace apppulse::ui {

namespace theme {
inline const QColor kBackground{0xf4, 0xf5, 0xfa};
inline const QColor kCard{0xff, 0xff, 0xff};
inline const QColor kBorder{0xe8, 0xe9, 0xf1};
inline const QColor kTrack{0xee, 0xf0, 0xf6};        // ilerleme çubuğu zemini, ızgara
inline const QColor kNav{0x1f, 0x24, 0x40};
inline const QColor kText{0x1c, 0x20, 0x33};
inline const QColor kMuted{0x8a, 0x8f, 0xa3};
inline const QColor kAccent{0x6c, 0x5c, 0xe7};       // mor: ana seri, seçili menü
inline const QColor kAccentSoft{0xee, 0xec, 0xfd};
inline const QColor kTeal{0x2b, 0xb3, 0xa3};
inline const QColor kAmber{0xf4, 0xa6, 0x3b};
inline const QColor kBlue{0x5b, 0x8d, 0xef};
inline const QColor kGray{0xc9, 0xcc, 0xd8};         // belirsiz / veri yok
inline const QColor kGood{0x1f, 0x9d, 0x6b};
inline const QColor kGoodSoft{0xe3, 0xf6, 0xee};
inline const QColor kBad{0xd6, 0x45, 0x45};
inline const QColor kBadSoft{0xfd, 0xec, 0xec};
inline const QColor kWarnSoft{0xfe, 0xf3, 0xe2};

// Windows'un simge yazı tipi (Windows 10/11'de hazır gelir): menü ve kart simgeleri.
inline const QString kIconFont = QStringLiteral("Segoe MDL2 Assets");

QString styleSheet();   // pencereye bir kez uygulanır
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

} // namespace apppulse::ui
