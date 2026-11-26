#pragma once
// Sparkline - Kart içindeki küçük eğilim çizgisi (Tampon 19a). Eksen, yazı yok: yalnızca biçim.
// Ayrıntı (değerler) kartın ipucunda ve büyük grafikte.

#include <QColor>
#include <QWidget>

#include <vector>

namespace apppulse::ui {

class Sparkline : public QWidget {
public:
    explicit Sparkline(QWidget* parent = nullptr);

    void setValues(std::vector<double> values, const QColor& color);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> values_;
    QColor color_;
};

} // namespace apppulse::ui
