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
inline const QColor kSurface{0xff, 0xff, 0xff};
inline const QColor kTextPrimary{0x0b, 0x0b, 0x0b};
inline const QColor kTextSecondary{0x52, 0x51, 0x4e};
inline const QColor kMuted{0x89, 0x87, 0x81};       // eksen yazıları, boş durum
inline const QColor kGrid{0xe1, 0xe0, 0xd9};        // yardımcı çizgiler (1 px, düz)
inline const QColor kBaseline{0xc3, 0xc2, 0xb7};    // taban / sıfır çizgisi
inline const QColor kSeries{0x2a, 0x78, 0xd6};      // tek seri: mavi
} // namespace chart_colors

class ChartWidget : public QWidget {
public:
    explicit ChartWidget(QWidget* parent = nullptr);

    // Grafiğin üstünde yazan başlık (tek serili grafikte lejant yerine geçer).
    void setTitle(const QString& title);
    void setEmptyText(const QString& text);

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
