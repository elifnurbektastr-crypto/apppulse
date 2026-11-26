#pragma once
// AreaTrendChart - Genel bakıştaki haftalık kayıp eğrisi (Tampon 19a).
// Yumuşak çizgi + altı dolgulu alan; son nokta bir balonla vurgulanır (en güncel değer).
// Değerler eksende kısaltılır ("12 bin"); tam değer fareyle üzerine gelince ipucunda.

#include "ui/ChartWidget.h"

#include <vector>

namespace apppulse::ui {

class AreaTrendChart : public ChartWidget {
public:
    struct Point {
        QString axisLabel;   // alt eksende: "09.11"
        double value = 0.0;
        QString tooltip;
    };

    explicit AreaTrendChart(QWidget* parent = nullptr);

    void setPoints(std::vector<Point> points);

protected:
    bool hasData() const override;
    void paintChart(QPainter& painter, const QRectF& area) override;
    QString tooltipAt(const QPointF& position) const override;

private:
    std::vector<Point> points_;
    std::vector<double> xs_;   // çizilen noktaların x'i (ipucu: en yakın nokta)
    QRectF plot_;
};

} // namespace apppulse::ui
