#pragma once
// -----------------------------------------------------------------------------
// IssuesTab - "Sorunlar (yıllık kayba göre)" sekmesi (Tampon 16a)
// -----------------------------------------------------------------------------
// Tüm açık sorunlar yıllık kayba göre; yanında öncelik listesindeki yeri ("en pahalı ≠ en
// öncelikli") ve atamanın karşılaştırmalı kontrolü (Tampon 9; ipucunda medyanlar).

#include "ui/IDashboardView.h"

#include <QWidget>

class QTableWidget;

namespace apppulse::ui {

class IssuesTab : public QWidget, public IDashboardView {
public:
    explicit IssuesTab(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    QTableWidget* table_ = nullptr;
};

} // namespace apppulse::ui
