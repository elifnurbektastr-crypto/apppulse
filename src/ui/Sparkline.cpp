#include "ui/Sparkline.h"

#include "ui/Theme.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace apppulse::ui {

Sparkline::Sparkline(QWidget* parent)
    : QWidget(parent)
    , color_(theme::kAccent)
{
    setFixedSize(96, 36);
}

void Sparkline::setValues(std::vector<double> values, const QColor& color)
{
    values_ = std::move(values);
    color_ = color;
    update();
}

void Sparkline::paintEvent(QPaintEvent* /*event*/)
{
    if (values_.size() < 2) {
        return;   // tek nokta bir eğilim değildir: hiçbir şey çizilmez
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF area = QRectF(rect()).adjusted(2, 4, -2, -4);
    const auto [minIt, maxIt] = std::minmax_element(values_.begin(), values_.end());
    const double low = *minIt;
    const double span = std::max(*maxIt - low, 1e-9);
    const double step = area.width() / static_cast<double>(values_.size() - 1);

    QPainterPath line;
    for (std::size_t i = 0; i < values_.size(); ++i) {
        const QPointF p(area.left() + step * static_cast<double>(i),
                        area.bottom() - (values_[i] - low) / span * area.height());
        if (i == 0) {
            line.moveTo(p);
        } else {
            line.lineTo(p);
        }
    }
    QPainterPath fill = line;
    fill.lineTo(area.right(), area.bottom());
    fill.lineTo(area.left(), area.bottom());
    fill.closeSubpath();
    QLinearGradient gradient(area.topLeft(), area.bottomLeft());
    QColor top = color_;
    top.setAlpha(70);
    QColor bottom = color_;
    bottom.setAlpha(0);
    gradient.setColorAt(0.0, top);
    gradient.setColorAt(1.0, bottom);
    painter.fillPath(fill, gradient);
    painter.setPen(QPen(color_, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(line);
}

} // namespace apppulse::ui
