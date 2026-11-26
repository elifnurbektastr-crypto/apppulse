#pragma once
// -----------------------------------------------------------------------------
// BudgetPage - "Bütçe planı" (Tampon 20b)
// -----------------------------------------------------------------------------
// Yönetici bütçeyi yazar, "En iyisini seç" der: toplam maliyeti bütçeyi aşmayan ve ilk yıl net
// faydayı en yükselten düzeltmeler işaretlenir (BudgetPlanner). İşaretler elle de değiştirilebilir:
// "ya yalnızca şu ikisini yaparsam?" Üstteki rakamlar her değişiklikte yeniden toplanır ve en iyi
// kombinasyonla karşılaştırılır. Hesap application katmanında; bu sınıf yalnızca gösterir.

#include "application/DashboardService.h"
#include "ui/IDashboardView.h"

#include <QWidget>

#include <cstdint>
#include <set>
#include <vector>

class QLabel;
class QLineEdit;
class QTableWidget;

namespace apppulse::ui {

class BudgetPage : public QWidget, public IDashboardView {
public:
    explicit BudgetPage(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    double budget() const;            // girilmemiş / geçersizse 0
    void selectBest();                // "En iyisini seç"
    void updateSummary();             // işaretlere göre rakamlar
    std::vector<std::int64_t> checkedIds() const;

    QLineEdit* budgetInput_ = nullptr;
    QLabel* selectedValue_ = nullptr;
    QLabel* selectedNote_ = nullptr;
    QLabel* netValue_ = nullptr;
    QLabel* netNote_ = nullptr;
    QLabel* remainingValue_ = nullptr;
    QLabel* remainingNote_ = nullptr;
    QLabel* verdict_ = nullptr;
    QTableWidget* table_ = nullptr;

    std::vector<application::DashboardRow> rows_;
    double annualLossTl_ = 0.0;
    std::set<std::int64_t> checked_;   // yenilemede (filtre, varsayım) işaretler korunur
    bool filling_ = false;             // tablo doldurulurken işaret değişikliği sayılmaz
    bool initialized_ = false;         // ilk gösterim yapıldı mı
};

} // namespace apppulse::ui
