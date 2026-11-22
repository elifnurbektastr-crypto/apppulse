#pragma once
// -----------------------------------------------------------------------------
// SummaryCards - üstteki beş gösterge kartı (Tampon 16b)
// -----------------------------------------------------------------------------
// Yıllık kayıp (senaryo aralığı ve yıllık hacim notuyla), dönem kaybı, veri güvenilirliği,
// sınıflandırılmamış kayıp, yatırım sızıntısı. Yalnızca gösterir; rakamlar DashboardData'dan.

#include "ui/IDashboardView.h"

#include <QWidget>

class QLabel;

namespace apppulse::ui {

class SummaryCards : public QWidget, public IDashboardView {
public:
    explicit SummaryCards(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    QLabel* annualLossValue_ = nullptr;
    QLabel* annualLossNote_ = nullptr;
    QLabel* periodLossValue_ = nullptr;
    QLabel* reliabilityValue_ = nullptr;
    QLabel* unclassifiedValue_ = nullptr;
    QLabel* leakageValue_ = nullptr;
    QLabel* leakageNote_ = nullptr;
};

} // namespace apppulse::ui
