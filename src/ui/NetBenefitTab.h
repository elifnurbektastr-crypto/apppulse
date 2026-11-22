#pragma once
// -----------------------------------------------------------------------------
// NetBenefitTab - "Net fayda" sekmesi (Tampon 16a; grafik Tampon 6c)
// -----------------------------------------------------------------------------
// Sorun başına ilk yıl net fayda: sıfırın iki yanına çubuk + kötümser–iyimser aralık.
// Sıra öncelik listesiyle aynı (seçili sıralama).

#include "ui/IDashboardView.h"

#include <QWidget>

namespace apppulse::ui {

class DivergingRangeChart;

class NetBenefitTab : public QWidget, public IDashboardView {
public:
    explicit NetBenefitTab(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    DivergingRangeChart* chart_ = nullptr;
};

} // namespace apppulse::ui
