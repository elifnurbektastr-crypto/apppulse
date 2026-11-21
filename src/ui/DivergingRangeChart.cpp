#include "ui/DivergingRangeChart.h"

#include "application/ChartScale.h"
#include "ui/UiText.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPen>

#include <algorithm>
#include <utility>

namespace apppulse::ui {

namespace {
constexpr double kMaxBarThickness = 24.0;
constexpr double kGap = 10.0;              // sütunlar arası boşluk
constexpr double kCapHeight = 8.0;         // aralık çizgisinin uç çentikleri
constexpr double kSwatch = 10.0;           // lejant kutucuğu
const QColor kNegative{0xe3, 0x49, 0x48};  // eksi çubuk (kırmızı), doğrulandı
} // namespace

DivergingRangeChart::DivergingRangeChart(QWidget* parent)
    : ChartWidget(parent)
{
}

void DivergingRangeChart::setRows(std::vector<Row> rows)
{
    rows_ = std::move(rows);
    hitAreas_.clear();
    update();
}

void DivergingRangeChart::setLegend(const QString& positive, const QString& negative, const QString& range)
{
    positiveLegend_ = positive;
    negativeLegend_ = negative;
    rangeLegend_ = range;
    update();
}

bool DivergingRangeChart::hasData() const
{
    return !rows_.empty();
}

double DivergingRangeChart::drawLegend(QPainter& painter, const QRectF& area) const
{
    const QFontMetricsF metrics(painter.font());
    const double height = metrics.height();
    const double swatchTop = area.top() + (height - kSwatch) / 2.0;
    double x = area.left();

    auto label = [&](const QString& text) {
        painter.setPen(chart_colors::kTextSecondary);   // lejant metni de metin renginde
        const double width = metrics.horizontalAdvance(text);
        painter.drawText(QRectF(x, area.top(), width + 1.0, height), Qt::AlignLeft | Qt::AlignVCenter, text);
        x += width + 2.0 * kGap;
    };
    auto swatch = [&](const QColor& color) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(QRectF(x, swatchTop, kSwatch, kSwatch), 2.0, 2.0);
        x += kSwatch + 6.0;
    };

    swatch(chart_colors::kSeries);
    label(positiveLegend_);
    swatch(kNegative);
    label(negativeLegend_);
    painter.setPen(QPen(chart_colors::kTextSecondary, 2.0));
    const double midY = area.top() + height / 2.0;
    painter.drawLine(QPointF(x, midY), QPointF(x + 18.0, midY));
    painter.drawLine(QPointF(x, midY - 4.0), QPointF(x, midY + 4.0));
    painter.drawLine(QPointF(x + 18.0, midY - 4.0), QPointF(x + 18.0, midY + 4.0));
    x += 18.0 + 6.0;
    label(rangeLegend_);
    return height + 8.0;
}

void DivergingRangeChart::paintChart(QPainter& painter, const QRectF& fullArea)
{
    const QFontMetricsF metrics(painter.font());
    QRectF area = fullArea;
    area.setTop(area.top() + drawLegend(painter, area));
    const double axisHeight = metrics.height() + 6.0;
    const QRectF rowsArea(area.left(), area.top(), area.width(), area.height() - axisHeight);

    // Sütun genişlikleri. Uzun etiket, alanın %35'ini geçmesin diye "…" ile kısaltılır
    // (tam metin ipucunda); sağdaki değer sütunu en uzun değer kadar.
    double labelWidth = 0.0;
    double valueWidth = 0.0;
    double minValue = 0.0;   // sıfır her zaman eksende
    double maxValue = 0.0;
    for (const Row& row : rows_) {
        labelWidth = std::max(labelWidth, metrics.horizontalAdvance(row.label));
        valueWidth = std::max(valueWidth, metrics.horizontalAdvance(row.valueText));
        minValue = std::min({minValue, row.value, row.low, row.high});
        maxValue = std::max({maxValue, row.value, row.low, row.high});
    }
    labelWidth = std::min(labelWidth, area.width() * 0.35);
    const double plotLeft = area.left() + labelWidth + kGap;
    const double plotRight = area.right() - valueWidth - kGap;
    if (plotRight <= plotLeft) {
        return;   // pencere çok dar: çizecek yer yok (tablo yine görünür)
    }
    const application::AxisScale scale = application::niceScale(minValue, maxValue, 5);
    auto xOf = [&](double value) { return plotLeft + scale.fraction(value) * (plotRight - plotLeft); };

    // 1) Yardımcı çizgiler ve eksen yazıları (en altta, en sönük).
    for (double tick : scale.ticks) {
        const double x = xOf(tick);
        painter.setPen(QPen(chart_colors::kGrid, 1.0));
        painter.drawLine(QPointF(x, rowsArea.top()), QPointF(x, rowsArea.bottom()));
        painter.setPen(chart_colors::kMuted);
        const QString text = formatNumber(tick, 0);
        const double width = metrics.horizontalAdvance(text);
        painter.drawText(QRectF(x - width / 2.0 - 2.0, rowsArea.bottom() + 4.0, width + 4.0, metrics.height()),
                         Qt::AlignCenter, text);
    }

    // 2) Satırlar.
    const double band = rowsArea.height() / static_cast<double>(rows_.size());
    const double thickness = std::min(kMaxBarThickness, band * 0.5);
    const double zeroX = xOf(0.0);
    hitAreas_.clear();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const Row& row = rows_[i];
        const double bandTop = rowsArea.top() + band * static_cast<double>(i);
        const double centerY = bandTop + band / 2.0;

        painter.setPen(chart_colors::kTextPrimary);
        painter.drawText(QRectF(area.left(), bandTop, labelWidth, band), Qt::AlignRight | Qt::AlignVCenter,
                         metrics.elidedText(row.label, Qt::ElideRight, labelWidth));

        painter.setPen(Qt::NoPen);
        painter.setBrush(row.value >= 0.0 ? chart_colors::kSeries : kNegative);
        painter.drawPath(horizontalBar(zeroX, xOf(row.value), centerY - thickness / 2.0, thickness));

        // Aralık çizgisi: önce beyaz halka (4 px), üstüne koyu gri çizgi (2 px).
        const double lowX = xOf(std::min(row.low, row.high));
        const double highX = xOf(std::max(row.low, row.high));
        const double capTop = centerY - kCapHeight / 2.0;
        const double capBottom = centerY + kCapHeight / 2.0;
        for (const auto& [color, width] : {std::pair{chart_colors::kSurface, 4.0},
                                           std::pair{chart_colors::kTextSecondary, 2.0}}) {
            painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(lowX, centerY), QPointF(highX, centerY));
            painter.drawLine(QPointF(lowX, capTop), QPointF(lowX, capBottom));
            painter.drawLine(QPointF(highX, capTop), QPointF(highX, capBottom));
        }

        painter.setPen(chart_colors::kTextPrimary);
        painter.drawText(QRectF(plotRight + kGap, bandTop, valueWidth, band), Qt::AlignRight | Qt::AlignVCenter,
                         row.valueText);

        hitAreas_.emplace_back(area.left(), bandTop, area.width(), band);
    }

    // 3) Sıfır çizgisi en üstte: çubukların başladığı ortak taban.
    painter.setPen(QPen(chart_colors::kBaseline, 1.0));
    painter.drawLine(QPointF(zeroX, rowsArea.top()), QPointF(zeroX, rowsArea.bottom()));
}

QString DivergingRangeChart::tooltipAt(const QPointF& position) const
{
    for (std::size_t i = 0; i < hitAreas_.size() && i < rows_.size(); ++i) {
        if (hitAreas_[i].contains(position)) {
            return rows_[i].tooltip;
        }
    }
    return {};
}

} // namespace apppulse::ui
