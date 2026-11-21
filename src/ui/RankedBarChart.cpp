#include "ui/RankedBarChart.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPen>

#include <algorithm>

namespace apppulse::ui {

namespace {
constexpr double kMaxBarThickness = 24.0;   // çubuk satırı doldurmaz; kalan boşluk "hava"
constexpr double kLabelGap = 10.0;          // etiket ile taban çizgisi arası
constexpr double kValueGap = 6.0;           // çubuk ucu ile değer yazısı arası
} // namespace

RankedBarChart::RankedBarChart(QWidget* parent)
    : ChartWidget(parent)
{
}

void RankedBarChart::setBars(std::vector<Bar> bars)
{
    // stable_sort: eşit değerlerde gelen sıra korunur (her yenilemede yer değiştirmesinler).
    std::stable_sort(bars.begin(), bars.end(), [](const Bar& a, const Bar& b) { return a.value > b.value; });
    bars_ = std::move(bars);
    hitAreas_.clear();
    update();
}

bool RankedBarChart::hasData() const
{
    return !bars_.empty();
}

void RankedBarChart::paintChart(QPainter& painter, const QRectF& area)
{
    const QFontMetricsF metrics(painter.font());
    double labelWidth = 0.0;
    double valueWidth = 0.0;
    double maxValue = 0.0;
    for (const Bar& bar : bars_) {
        labelWidth = std::max(labelWidth, metrics.horizontalAdvance(bar.label));
        valueWidth = std::max(valueWidth, metrics.horizontalAdvance(bar.valueText));
        maxValue = std::max(maxValue, bar.value);
    }

    // Yerleşim: [etiketler][taban | çubuklar ......][değer yazısı için yer]
    // Değer yazısına en uzun yazı kadar yer ayrılır: en uzun çubuğun yazısı bile kesilmez.
    const double baselineX = area.left() + labelWidth + kLabelGap;
    const double plotWidth = std::max(0.0, area.right() - baselineX - kValueGap - valueWidth);
    const double band = area.height() / static_cast<double>(bars_.size());
    const double thickness = std::min(kMaxBarThickness, band * 0.6);

    hitAreas_.clear();
    for (std::size_t i = 0; i < bars_.size(); ++i) {
        const Bar& bar = bars_[i];
        const double bandTop = area.top() + band * static_cast<double>(i);
        const double barTop = bandTop + (band - thickness) / 2.0;
        const double length = maxValue > 0.0 ? std::max(0.0, bar.value) / maxValue * plotWidth : 0.0;

        painter.setPen(Qt::NoPen);
        painter.setBrush(chart_colors::kSeries);
        painter.drawPath(horizontalBar(baselineX, baselineX + length, barTop, thickness));

        // Etiket ve değer METİN renginde (seri renginde değil).
        painter.setPen(chart_colors::kTextPrimary);
        painter.drawText(QRectF(area.left(), bandTop, labelWidth, band), Qt::AlignRight | Qt::AlignVCenter,
                         bar.label);
        painter.setPen(chart_colors::kTextSecondary);
        painter.drawText(QRectF(baselineX + length + kValueGap, bandTop, valueWidth, band),
                         Qt::AlignLeft | Qt::AlignVCenter, bar.valueText);

        // İpucu alanı: satırın tamamı (ince çubuğu tam hedeflemek gerekmesin).
        hitAreas_.emplace_back(area.left(), bandTop, area.width(), band);
    }

    // Taban çizgisi: çubukların başladığı tek ortak çizgi.
    painter.setPen(QPen(chart_colors::kBaseline, 1.0));
    painter.drawLine(QPointF(baselineX, area.top()), QPointF(baselineX, area.bottom()));
}

QString RankedBarChart::tooltipAt(const QPointF& position) const
{
    for (std::size_t i = 0; i < hitAreas_.size() && i < bars_.size(); ++i) {
        if (hitAreas_[i].contains(position)) {
            return bars_[i].tooltip;
        }
    }
    return {};
}

} // namespace apppulse::ui
