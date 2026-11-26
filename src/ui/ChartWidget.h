#pragma once
// -----------------------------------------------------------------------------
// ChartWidget - paneldeki tüm grafiklerin ortak taban sınıfı (Tampon 6b)
// -----------------------------------------------------------------------------
// Desen: TEMPLATE METHOD. Taban sınıf akışı sabitler:
//   paintEvent:     zemin -> başlık -> (veri yoksa "veri yok" yazısı | paintChart)
//   mouseMoveEvent: tooltipAt(fare konumu) -> ipucu göster / gizle
// Alt sınıf yalnızca DEĞİŞEN parçaları yazar: hasData, paintChart, tooltipAt.
// Böylece her grafik aynı zemin, başlık, boş durum ve ipucu davranışını kendiliğinden alır.
//
// Neden Qt Charts değil? (Onaylanan karar 1) Ek kurulum ve GPL lisansı gerektirir ve
// Qt 6.8 itibarıyla yerini Qt Graphs'a bırakıyor. Kendi çizdiğimizde çubuk kalınlığı,
// renk, etiket gibi her ayrıntı kontrolümüzde ve QPainter öğrenilmiş olur.
//
// Renkler (dataviz kuralları, doğrulama aracıyla ölçüldü, docs/VARSAYIMLAR.md):
// zemin beyaz (tablolarla aynı), metin koyu gri tonları, seri rengi tek mavi.
// METİN HİÇBİR ZAMAN SERİ RENGİNDE YAZILMAZ: kimlik, metnin yanındaki renkli işaretten gelir.

#include <QColor>
#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QWidget>

class QPainter;

namespace apppulse::ui {

namespace chart_colors {
// Tampon 19a: Renkler panel temasıyla aynı (ui/Theme.h); grafikler QSS'ten etkilenmediği için burada.
inline const QColor kSurface{0xff, 0xff, 0xff};
inline const QColor kTextPrimary{0x1c, 0x20, 0x33};
inline const QColor kTextSecondary{0x5a, 0x5f, 0x74};
inline const QColor kMuted{0x8a, 0x8f, 0xa3};       // eksen yazıları, boş durum
inline const QColor kGrid{0xee, 0xf0, 0xf6};        // yardımcı çizgiler (1 px, düz)
inline const QColor kBaseline{0xd5, 0xd8, 0xe3};    // taban / sıfır çizgisi
inline const QColor kSeries{0x6c, 0x5c, 0xe7};      // tek seri: mor (tema vurgusu)
} // namespace chart_colors

class ChartWidget : public QWidget {
public:
    explicit ChartWidget(QWidget* parent = nullptr);

    // Grafiğin üstünde yazan başlık (tek serili grafikte lejant yerine geçer).
    void setTitle(const QString& title);
    void setEmptyText(const QString& text);

    // Tampon 21b: Grafiğin doğal boyutu (düzen, sayfayı doldurmak yerine bunu kullanır).
    QSize sizeHint() const override { return {480, preferredHeight()}; }
    virtual int preferredHeight() const { return 300; }

protected:
    // --- Alt sınıfın dolduracağı "boşluklar" (Template Method) ---
    virtual bool hasData() const = 0;
    // area: başlığın altında kalan çizim alanı. Vuruş alanlarını (ipucu için) burada saklayabilir.
    virtual void paintChart(QPainter& painter, const QRectF& area) = 0;
    // Bu noktada bir işaret varsa ipucu metni, yoksa boş metin.
    virtual QString tooltipAt(const QPointF& position) const = 0;

    // Yatay çubuk: taban tarafı KÖŞELİ, veri ucu 4 px YUVARLAK. valueX < baselineX ise
    // çubuk sola (eksi değer) uzanır. Uzunluk çok küçükse boş yol döner.
    static QPainterPath horizontalBar(double baselineX, double valueX, double top, double height);

    // --- Qt olayları: akış burada sabit; alt sınıflar bunları EZMEZ ---
    void paintEvent(QPaintEvent* event) final;
    void mouseMoveEvent(QMouseEvent* event) final;
    void leaveEvent(QEvent* event) final;

private:
    QString title_;
    QString emptyText_;
};

} // namespace apppulse::ui
