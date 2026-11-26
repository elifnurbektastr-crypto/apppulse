#include "ui/ChartWidget.h"

#include "ui/Translate.h"

#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>
#include <cmath>

namespace apppulse::ui {

namespace {
constexpr double kPadding = 12.0;
constexpr double kCornerRadius = 4.0;
} // namespace

ChartWidget::ChartWidget(QWidget* parent)
    : QWidget(parent)
    , emptyText_(T("Gösterilecek veri yok"))
{
    // Fare düğmeye basılmadan da hareket olayı gelsin (üzerine gelince ipucu).
    setMouseTracking(true);
    // En küçük yükseklik düşük tutulur: Grafik sekmeleri üstteki öncelik tablosundan yer çalmasın.
    setMinimumHeight(110);
}

void ChartWidget::setTitle(const QString& title)
{
    title_ = title;
    update();
}

void ChartWidget::setEmptyText(const QString& text)
{
    emptyText_ = text;
    update();
}

void ChartWidget::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);   // yuvarlak uçlar ve çizgiler pürüzsüz
    painter.fillRect(rect(), chart_colors::kSurface);

    QRectF area = QRectF(rect()).adjusted(kPadding, kPadding, -kPadding, -kPadding);
    if (!title_.isEmpty()) {
        QFont titleFont = font();
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(chart_colors::kTextPrimary);
        const double height = QFontMetricsF(titleFont).height();
        painter.drawText(QRectF(area.left(), area.top(), area.width(), height), Qt::AlignLeft | Qt::AlignVCenter,
                         title_);
        area.setTop(area.top() + height + 8.0);
        painter.setFont(font());
    }

    if (!hasData()) {
        painter.setPen(chart_colors::kMuted);
        painter.drawText(area, Qt::AlignCenter, emptyText_);
        return;
    }
    painter.save();   // alt sınıf kalem/fırça değiştirse de sonraki çizimi etkilemesin
    paintChart(painter, area);
    painter.restore();
}

void ChartWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QString text = hasData() ? tooltipAt(event->position()) : QString();
    if (text.isEmpty()) {
        QToolTip::hideText();
    } else {
        QToolTip::showText(event->globalPosition().toPoint(), text, this);
    }
}

void ChartWidget::leaveEvent(QEvent* /*event*/)
{
    QToolTip::hideText();
}

QPainterPath ChartWidget::horizontalBar(double baselineX, double valueX, double top, double height)
{
    QPainterPath path;
    const double length = std::abs(valueX - baselineX);
    if (length < 0.5) {
        return path;   // sıfır değer: çubuk yok
    }
    const double r = std::min({kCornerRadius, length, height / 2.0});
    const double bottom = top + height;
    path.moveTo(baselineX, top);
    if (valueX > baselineX) {
        // Sağa uzanan çubuk: sağ üst ve sağ alt köşe yuvarlak.
        path.lineTo(valueX - r, top);
        path.arcTo(QRectF(valueX - 2 * r, top, 2 * r, 2 * r), 90.0, -90.0);
        path.lineTo(valueX, bottom - r);
        path.arcTo(QRectF(valueX - 2 * r, bottom - 2 * r, 2 * r, 2 * r), 0.0, -90.0);
    } else {
        // Sola uzanan çubuk (eksi değer): sol köşeler yuvarlak.
        path.lineTo(valueX + r, top);
        path.arcTo(QRectF(valueX, top, 2 * r, 2 * r), 90.0, 90.0);
        path.lineTo(valueX, bottom - r);
        path.arcTo(QRectF(valueX, bottom - 2 * r, 2 * r, 2 * r), 180.0, 90.0);
    }
    path.lineTo(baselineX, bottom);
    path.closeSubpath();
    return path;
}

} // namespace apppulse::ui
