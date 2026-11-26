#include "ui/DonutChart.h"

#include "ui/Theme.h"
#include "ui/UiText.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace apppulse::ui {

namespace {
constexpr double kRingWidth = 24.0;
constexpr double kGapDegrees = 1.5;   // dilimler arasında ince boşluk (ayırt edilsin)
} // namespace

DonutChart::DonutChart(QWidget* parent)
    : ChartWidget(parent)
{
    setMinimumHeight(170);
}

void DonutChart::setSlices(std::vector<Slice> slices, const QString& centerValue, const QString& centerCaption)
{
    slices.erase(std::remove_if(slices.begin(), slices.end(), [](const Slice& s) { return s.value <= 0.0; }),
                 slices.end());
    std::stable_sort(slices.begin(), slices.end(), [](const Slice& a, const Slice& b) { return a.value > b.value; });
    slices_ = std::move(slices);
    centerValue_ = centerValue;
    centerCaption_ = centerCaption;
    update();
}

double DonutChart::total() const
{
    return std::accumulate(slices_.begin(), slices_.end(), 0.0,
                           [](double sum, const Slice& s) { return sum + s.value; });
}

bool DonutChart::hasData() const
{
    return total() > 0.0;
}

void DonutChart::paintChart(QPainter& painter, const QRectF& area)
{
    const double diameter = std::min(area.height(), area.width() * 0.46);
    outerRadius_ = diameter / 2.0;
    innerRadius_ = outerRadius_ - kRingWidth;
    center_ = QPointF(area.left() + outerRadius_ + 4.0, area.center().y());
    const QRectF ring(center_.x() - outerRadius_ + kRingWidth / 2.0, center_.y() - outerRadius_ + kRingWidth / 2.0,
                      diameter - kRingWidth, diameter - kRingWidth);

    const double sum = total();
    double angle = 90.0;   // saat 12'den başla, saat yönünde
    for (const Slice& slice : slices_) {
        const double span = slice.value / sum * 360.0;
        const double gap = slices_.size() > 1 ? std::min(kGapDegrees, span / 3.0) : 0.0;
        painter.setPen(QPen(slice.color, kRingWidth, Qt::SolidLine, Qt::FlatCap));
        painter.drawArc(ring, qRound((angle - gap / 2.0) * 16.0), qRound(-(span - gap) * 16.0));
        angle -= span;
    }

    // Ortadaki toplam.
    QFont big = painter.font();
    big.setBold(true);
    big.setPointSizeF(big.pointSizeF() * 1.25);
    painter.setFont(big);
    painter.setPen(theme::kText);
    const QRectF inner(center_.x() - innerRadius_, center_.y() - innerRadius_, innerRadius_ * 2.0, innerRadius_ * 2.0);
    painter.drawText(inner.adjusted(0, 0, 0, -inner.height() * 0.22), Qt::AlignCenter, centerValue_);
    QFont small = painter.font();
    small.setBold(false);
    small.setPointSizeF(small.pointSizeF() / 1.25 * 0.9);
    painter.setFont(small);
    painter.setPen(theme::kMuted);
    painter.drawText(inner.adjusted(0, inner.height() * 0.30, 0, 0), Qt::AlignCenter, centerCaption_);

    // Lejant: nokta, ad, pay (sağa yaslı).
    QFont legendFont = painter.font();
    legendFont.setPointSizeF(legendFont.pointSizeF() / 0.9);
    painter.setFont(legendFont);
    const QFontMetricsF metrics(legendFont);
    const double left = center_.x() + outerRadius_ + 24.0;
    const double rowHeight = metrics.height() + 12.0;
    double y = area.center().y() - rowHeight * static_cast<double>(slices_.size()) / 2.0;
    legendRows_.clear();
    for (const Slice& slice : slices_) {
        const QRectF row(left, y, area.right() - left, rowHeight);
        legendRows_.push_back(row);
        painter.setPen(Qt::NoPen);
        painter.setBrush(slice.color);
        painter.drawRoundedRect(QRectF(left, row.center().y() - 5.0, 10.0, 10.0), 3.0, 3.0);
        painter.setPen(theme::kText);
        painter.drawText(row.adjusted(18.0, 0, -50.0, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         metrics.elidedText(slice.label, Qt::ElideRight, row.width() - 70.0));
        QFont bold = legendFont;
        bold.setBold(true);
        painter.setFont(bold);
        painter.drawText(row, Qt::AlignRight | Qt::AlignVCenter, formatPercent(slice.value / sum));
        painter.setFont(legendFont);
        y += rowHeight;
    }
}

QString DonutChart::tooltipAt(const QPointF& position) const
{
    for (std::size_t i = 0; i < legendRows_.size(); ++i) {
        if (legendRows_[i].contains(position)) {
            return slices_[i].tooltip;
        }
    }
    const QPointF d = position - center_;
    const double r = std::hypot(d.x(), d.y());
    if (r < innerRadius_ || r > outerRadius_) {
        return QString();
    }
    // Saat 12'den saat yönünde açı (0–360).
    double angle = qRadiansToDegrees(std::atan2(d.x(), -d.y()));
    if (angle < 0.0) {
        angle += 360.0;
    }
    const double sum = total();
    double start = 0.0;
    for (const Slice& slice : slices_) {
        const double span = slice.value / sum * 360.0;
        if (angle < start + span) {
            return slice.tooltip;
        }
        start += span;
    }
    return QString();
}

} // namespace apppulse::ui
