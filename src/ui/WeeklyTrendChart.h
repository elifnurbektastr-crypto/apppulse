#pragma once
// -----------------------------------------------------------------------------
// WeeklyTrendChart - haftalık değer çizgisi + olay işareti (Tampon 6d)
// -----------------------------------------------------------------------------
// İlk kullanım: düzeltilen sorunun haftalık kaybı. Soru: "Düzeltmeden sonra kayıp
// gerçekten düştü mü?"
//
//   - Zaman eğilimi -> çizgi grafik. Her hafta, haftanın ORTASINA bir nokta.
//   - Dikey işaret: iyileştirme tarihi. Haftalar Pazartesi başladığı için işaret iki
//     hafta noktasının arasına düşer (o haftanın tamamı "sonra"dır).
//   - VURGU biçimi: Anlatılan kısım (sonra) mavi, bağlam (önce) gri. İki ayrı renk
//     "iki ayrı seri" gibi görünmesin diye bilinçli olarak tek vurgu rengi.
//     İki parça olduğu için lejant var; renk tek başına anlam taşımaz (ipucu ve tablo).
//   - Eksen 0'dan başlar (ChartScale): kayıp bir miktardır, kesik eksen düşüşü
//     olduğundan büyük gösterirdi.

#include "ui/ChartWidget.h"

#include <vector>

namespace apppulse::ui {

class WeeklyTrendChart : public ChartWidget {
public:
    struct Point {
        QString axisLabel;    // alt eksende: "09.11"
        double value = 0.0;
        bool afterEvent = false;
        QString tooltip;
    };

    explicit WeeklyTrendChart(QWidget* parent = nullptr);

    // eventPosition: işaretin yeri, hafta cinsinden (0 = ilk haftanın başı, 5 = altıncı haftanın başı).
    void setSeries(std::vector<Point> points, double eventPosition, const QString& eventLabel);
    void setLegend(const QString& before, const QString& after);

protected:
    bool hasData() const override;
    void paintChart(QPainter& painter, const QRectF& area) override;
    QString tooltipAt(const QPointF& position) const override;

private:
    std::vector<Point> points_;
    double eventPosition_ = 0.0;
    QString eventLabel_;
    QString beforeLegend_;
    QString afterLegend_;
    std::vector<QRectF> hitAreas_;   // her haftanın dikey şeridi
};

} // namespace apppulse::ui
