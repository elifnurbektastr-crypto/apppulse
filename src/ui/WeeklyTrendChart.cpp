#include "ui/WeeklyTrendChart.h"

#include "application/ChartScale.h"
#include "ui/UiText.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <utility>

namespace apppulse::ui {

namespace {
constexpr double kGap = 10.0;
constexpr double kDotRadius = 4.0;   // 8 px nokta
constexpr double kRing = 2.0;        // noktanın çevresinde zemin renginde halka
} // namespace

WeeklyTrendChart::WeeklyTrendChart(QWidget* parent)
    : ChartWidget(parent)
{
}

void WeeklyTrendChart::setSeries(std::vector<Point> points, double eventPosition, const QString& eventLabel)
{
    points_ = std::move(points);
    eventPosition_ = eventPosition;
    eventLabel_ = eventLabel;
    hitAreas_.clear();
    update();
}

void WeeklyTrendChart::setLegend(const QString& before, const QString& after)
{
    beforeLegend_ = before;
    afterLegend_ = after;
    update();
}

bool WeeklyTrendChart::hasData() const
{
    return !points_.empty();
}

void WeeklyTrendChart::paintChart(QPainter& painter, const QRectF& fullArea)
{
    const QFontMetricsF metrics(painter.font());
    const double lineHeight = metrics.height();

    // --- Lejant (iki parça: önce gri, sonra mavi) ---
    double legendX = fullArea.left();
    const double legendY = fullArea.top() + lineHeight / 2.0;
    for (const auto& [color, text] : {std::pair{chart_colors::kMuted, beforeLegend_},
                                      std::pair{chart_colors::kSeries, afterLegend_}}) {
        painter.setPen(QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(legendX, legendY), QPointF(legendX + 18.0, legendY));
        legendX += 24.0;
        painter.setPen(chart_colors::kTextSecondary);
        const double width = metrics.horizontalAdvance(text);
        painter.drawText(QRectF(legendX, fullArea.top(), width + 1.0, lineHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         text);
        legendX += width + 2.0 * kGap;
    }

    // --- Yerleşim: [y ekseni yazıları][çizim alanı], altta hafta yazıları ---
    double maxValue = 0.0;
    for (const Point& point : points_) {
        maxValue = std::max(maxValue, point.value);
    }
    // Alçak grafikte daha az eksen çizgisi: yazılar üst üste binmesin (yaklaşık 30 px'te bir).
    const double plotHeightEstimate = fullArea.height() - 3.0 * lineHeight - 14.0;
    const int maxTicks = std::clamp(static_cast<int>(plotHeightEstimate / 30.0), 1, 4);
    const application::AxisScale scale = application::niceScale(0.0, maxValue, maxTicks);
    double axisWidth = 0.0;
    for (double tick : scale.ticks) {
        axisWidth = std::max(axisWidth, metrics.horizontalAdvance(formatNumber(tick, 0)));
    }
    // Üstte lejant ve işaret yazısı için iki satır, altta hafta yazıları için bir satır.
    const QRectF plot(fullArea.left() + axisWidth + kGap, fullArea.top() + 2.0 * lineHeight + 8.0,
                      fullArea.width() - axisWidth - kGap, fullArea.height() - 3.0 * lineHeight - 14.0);
    if (plot.width() <= 0.0 || plot.height() <= 0.0) {
        return;
    }
    const double count = static_cast<double>(points_.size());
    auto xOf = [&](double weekPosition) { return plot.left() + weekPosition / count * plot.width(); };
    auto yOf = [&](double value) { return plot.bottom() - scale.fraction(value) * plot.height(); };

    // 1) Yatay yardımcı çizgiler ve y ekseni yazıları.
    for (double tick : scale.ticks) {
        const double y = yOf(tick);
        painter.setPen(QPen(tick == 0.0 ? chart_colors::kBaseline : chart_colors::kGrid, 1.0));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter.setPen(chart_colors::kMuted);
        painter.drawText(QRectF(fullArea.left(), y - lineHeight / 2.0, axisWidth, lineHeight),
                         Qt::AlignRight | Qt::AlignVCenter, formatNumber(tick, 0));
    }

    // 2) Alt eksen: hafta yazıları. Çok hafta varsa sığacak kadar seyrek yazılır.
    double labelWidth = 0.0;
    for (const Point& point : points_) {
        labelWidth = std::max(labelWidth, metrics.horizontalAdvance(point.axisLabel));
    }
    const double slot = plot.width() / count;
    const int every = std::max(1, static_cast<int>(std::ceil((labelWidth + 8.0) / slot)));
    painter.setPen(chart_colors::kMuted);
    for (std::size_t i = 0; i < points_.size(); i += static_cast<std::size_t>(every)) {
        const double x = xOf(static_cast<double>(i) + 0.5);
        painter.drawText(QRectF(x - slot * every / 2.0, plot.bottom() + 4.0, slot * every, lineHeight),
                         Qt::AlignCenter, points_[i].axisLabel);
    }

    // 3) İşaret: iyileştirme tarihi (dikey ince çizgi + üstte yazı).
    if (eventPosition_ >= 0.0 && eventPosition_ <= count) {
        const double x = xOf(eventPosition_);
        painter.setPen(QPen(chart_colors::kTextSecondary, 1.0));
        painter.drawLine(QPointF(x, plot.top() - 4.0), QPointF(x, plot.bottom()));
        const double width = metrics.horizontalAdvance(eventLabel_);
        // Yazı çizginin sağında; sığmıyorsa solunda.
        const double textX = (x + 6.0 + width <= fullArea.right()) ? x + 6.0 : x - 6.0 - width;
        painter.setPen(chart_colors::kTextPrimary);
        painter.drawText(QRectF(textX, plot.top() - lineHeight - 4.0, width + 1.0, lineHeight),
                         Qt::AlignLeft | Qt::AlignVCenter, eventLabel_);
    }

    // 4) Çizgi: her parça, bittiği noktanın rengini alır; "önce"den "sonra"ya geçen
    //    parça gri kalır (değişim sonraki noktada başlar).
    for (std::size_t i = 1; i < points_.size(); ++i) {
        const bool emphasized = points_[i - 1].afterEvent && points_[i].afterEvent;
        painter.setPen(QPen(emphasized ? chart_colors::kSeries : chart_colors::kMuted, 2.0, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        painter.drawLine(QPointF(xOf(static_cast<double>(i) - 0.5), yOf(points_[i - 1].value)),
                         QPointF(xOf(static_cast<double>(i) + 0.5), yOf(points_[i].value)));
    }

    // 5) Noktalar (zemin renginde halka ile) ve ipucu şeritleri.
    hitAreas_.clear();
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const QPointF center(xOf(static_cast<double>(i) + 0.5), yOf(points_[i].value));
        painter.setPen(Qt::NoPen);
        painter.setBrush(chart_colors::kSurface);
        painter.drawEllipse(center, kDotRadius + kRing, kDotRadius + kRing);
        painter.setBrush(points_[i].afterEvent ? chart_colors::kSeries : chart_colors::kMuted);
        painter.drawEllipse(center, kDotRadius, kDotRadius);
        // Şerit: haftanın tüm yüksekliği (küçük noktayı tam hedeflemek gerekmesin).
        hitAreas_.emplace_back(xOf(static_cast<double>(i)), plot.top(), slot, plot.height());
    }

    // Son noktanın değeri doğrudan yazılır (çizginin sonu "şu an nerede?" sorusunun cevabı).
    const Point& last = points_.back();
    const QPointF lastCenter(xOf(count - 0.5), yOf(last.value));
    const QString lastText = formatTl(last.value);
    const double lastWidth = metrics.horizontalAdvance(lastText);
    painter.setPen(chart_colors::kTextPrimary);
    painter.drawText(QRectF(std::min(lastCenter.x() - lastWidth / 2.0, fullArea.right() - lastWidth),
                            lastCenter.y() - kDotRadius - kRing - lineHeight - 2.0, lastWidth + 1.0, lineHeight),
                     Qt::AlignCenter, lastText);
}

QString WeeklyTrendChart::tooltipAt(const QPointF& position) const
{
    for (std::size_t i = 0; i < hitAreas_.size() && i < points_.size(); ++i) {
        if (hitAreas_[i].contains(position)) {
            return points_[i].tooltip;
        }
    }
    return {};
}

} // namespace apppulse::ui
