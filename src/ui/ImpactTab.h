#pragma once
// -----------------------------------------------------------------------------
// ImpactTab - "Önce / sonra" sekmesi (Tampon 16a; içerik Tampon önce/sonra + 6d)
// -----------------------------------------------------------------------------
// Uygulanan iyileştirmeler: "Tahmini tasarruf ≠ gerçekleşen tasarruf." Grafik üstte (haftalık
// eğilim), tablo altta (rakamlar). Tabloda seçilen satırın grafiği çizilir; sonuçlar sekmede
// saklanır, satır değişince yeniden hesap gerekmez.

#include "ui/IDashboardView.h"

#include <QWidget>

#include <vector>

class QTableWidget;

namespace apppulse::ui {

class WeeklyTrendChart;

class ImpactTab : public QWidget, public IDashboardView {
public:
    explicit ImpactTab(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    void showTrend(int row);   // seçilen iyileştirmenin haftalık grafiği (-1: boş)

    WeeklyTrendChart* chart_ = nullptr;
    QTableWidget* table_ = nullptr;
    std::vector<application::InterventionImpact> interventions_;
};

} // namespace apppulse::ui
