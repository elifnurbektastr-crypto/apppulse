#include "ui/AreaTrendChart.h"

#include "ui/Theme.h"
#include "ui/UiText.h"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace apppulse::ui {

namespace {

constexpr int kGridLines = 4;

// Eksen için "yuvarlak" üst sınır: 1, 2, 2.5, 5 × 10^n (çizgiler okunaklı değerlere düşsün).
double niceCeiling(double value)
{
    if (value <= 0.0) {
        return 1.0;
    }
    const double magnitude = std::pow(10.0, std::floor(std::log10(value)));
    for (const double step : {1.0, 2.0, 2.5, 5.0, 10.0}) {
        if (step * magnitude >= value) {
            return step * magnitude;
        }
    }
    return 10.0 * magnitude;
}

} // namespace

AreaTrendChart::AreaTrendChart(QWidget* parent)
    : ChartWidget(parent)
{
    setMinimumHeight(180);
}

void AreaTrendChart::setPoints(std::vector<Point> points)
{
    points_ = std::move(points);
    update();
}

bool AreaTrendChart::hasData() const
{
    return points_.size() >= 2;
}

void AreaTrendChart::paintChart(QPainter& painter, const QRectF& area)
{
    const QFontMetricsF metrics(painter.font());
    double maxValue = 0.0;
    for (const Point& p : points_) {
        maxValue = std::max(maxValue, p.value);
    }
    const double top = niceCeiling(maxValue * 1.1);
    const double labelWidth = metrics.horizontalAdvance(formatCompactTl(top)) + 10.0;
    plot_ = QRectF(area.left() + labelWidth, area.top() + 26.0, area.width() - labelWidth - 8.0,
                   area.height() - 26.0 - metrics.height() - 8.0);

    // Izgara: düz, açık çizgiler; değerler solda.
    for (int i = 0; i <= kGridLines; ++i) {
        const double y = plot_.bottom() - plot_.height() * i / kGridLines;
        painter.setPen(QPen(theme::kTrack, 1.0));
        painter.drawLine(QPointF(plot_.left(), y), QPointF(plot_.right(), y));
        painter.setPen(theme::kMuted);
        painter.drawText(QRectF(area.left(), y - 10.0, labelWidth - 8.0, 20.0), Qt::AlignRight | Qt::AlignVCenter,
                         formatCompactTl(top * i / kGridLines));
    }

    const double step = plot_.width() / static_cast<double>(points_.size() - 1);
    std::vector<QPointF> pts;
    xs_.clear();
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const double x = plot_.left() + step * static_cast<double>(i);
        pts.emplace_back(x, plot_.bottom() - points_[i].value / top * plot_.height());
        xs_.push_back(x);
        painter.setPen(theme::kMuted);
        painter.drawText(QRectF(x - 30.0, plot_.bottom() + 6.0, 60.0, metrics.height()), Qt::AlignCenter,
                         points_[i].axisLabel);
    }

    // Yumuşak eğri: Catmull-Rom -> kübik Bezier (noktalardan geçer, aşırı salınmaz).
    QPainterPath line(pts.front());
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const QPointF p0 = pts[i == 0 ? 0 : i - 1];
        const QPointF p1 = pts[i];
        const QPointF p2 = pts[i + 1];
        const QPointF p3 = pts[std::min(i + 2, pts.size() - 1)];
        QPointF c1 = p1 + (p2 - p0) / 6.0;
        QPointF c2 = p2 - (p3 - p1) / 6.0;
        // Kontrol noktaları tabanın altına inmesin (sıfırın altında kayıp yok).
        c1.setY(std::min(c1.y(), plot_.bottom()));
        c2.setY(std::min(c2.y(), plot_.bottom()));
        line.cubicTo(c1, c2, p2);
    }
    QPainterPath fill = line;
    fill.lineTo(pts.back().x(), plot_.bottom());
    fill.lineTo(pts.front().x(), plot_.bottom());
    fill.closeSubpath();
    QLinearGradient gradient(plot_.topLeft(), plot_.bottomLeft());
    QColor upper = theme::kAccent;
    upper.setAlpha(60);
    QColor lower = theme::kAccent;
    lower.setAlpha(0);
    gradient.setColorAt(0.0, upper);
    gradient.setColorAt(1.0, lower);
    painter.fillPath(fill, gradient);
    painter.setPen(QPen(theme::kAccent, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(line);

    // Son nokta: dikey kesikli çizgi, nokta ve değer balonu.
    const QPointF last = pts.back();
    painter.setPen(QPen(theme::kAccent, 1.0, Qt::DashLine));
    painter.drawLine(QPointF(last.x(), last.y()), QPointF(last.x(), plot_.bottom()));
    painter.setPen(QPen(Qt::white, 2.0));
    painter.setBrush(theme::kAccent);
    painter.drawEllipse(last, 5.0, 5.0);
    QFont bold = painter.font();
    bold.setBold(true);
    painter.setFont(bold);
    const QString text = points_.back().axisLabel + QStringLiteral(" · ") + formatCompactTl(points_.back().value);
    const double w = QFontMetricsF(bold).horizontalAdvance(text) + 16.0;
    const QRectF bubble(std::max(plot_.left(), last.x() - w), std::max(area.top(), last.y() - 34.0), w, 22.0);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(bubble, 6.0, 6.0);
    painter.setPen(Qt::white);
    painter.drawText(bubble, Qt::AlignCenter, text);
}

QString AreaTrendChart::tooltipAt(const QPointF& position) const
{
    if (xs_.empty() || !plot_.adjusted(-10, -30, 10, 30).contains(position)) {
        return QString();
    }
    std::size_t nearest = 0;
    for (std::size_t i = 1; i < xs_.size(); ++i) {
        if (std::abs(xs_[i] - position.x()) < std::abs(xs_[nearest] - position.x())) {
            nearest = i;
        }
    }
    return points_[nearest].tooltip;
}

} // namespace apppulse::ui
