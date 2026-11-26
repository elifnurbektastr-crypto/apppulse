#pragma once
// DonutChart - Halka grafik + yanında lejant (Tampon 19a): "Kayıp neden oluşuyor?"
// Ortada toplam; dilimler büyükten küçüğe; lejantta ad ve pay. Ayrıntı ipucunda.

#include "ui/ChartWidget.h"

#include <QColor>

#include <vector>

namespace apppulse::ui {

class DonutChart : public ChartWidget {
public:
    struct Slice {
        QString label;
        double value = 0.0;
        QColor color;
        QString tooltip;
    };

    explicit DonutChart(QWidget* parent = nullptr);

    void setSlices(std::vector<Slice> slices, const QString& centerValue, const QString& centerCaption);

protected:
    bool hasData() const override;
    void paintChart(QPainter& painter, const QRectF& area) override;
    QString tooltipAt(const QPointF& position) const override;

private:
    double total() const;

    std::vector<Slice> slices_;
    QString centerValue_;
    QString centerCaption_;
    QPointF center_;
    double outerRadius_ = 0.0;
    double innerRadius_ = 0.0;
    std::vector<QRectF> legendRows_;
};

} // namespace apppulse::ui
