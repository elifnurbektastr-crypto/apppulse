#pragma once
// -----------------------------------------------------------------------------
// RootCauseTab - "Kök nedene göre kayıp" sekmesi (Tampon 16a; içerik İş birimi 2)
// -----------------------------------------------------------------------------
// Kayıp hangi tür nedenden geliyor, kimin işi? Grafik solda (tek bakışta "en çok nereden?"),
// tablo sağda (kesin rakamlar ve aksiyon), altta teknik olmayan pay.

#include "ui/IDashboardView.h"

#include <QWidget>

class QLabel;
class QTableWidget;

namespace apppulse::ui {

class RankedBarChart;

class RootCauseTab : public QWidget, public IDashboardView {
public:
    explicit RootCauseTab(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    RankedBarChart* chart_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* nonTechnicalLabel_ = nullptr;
};

} // namespace apppulse::ui
