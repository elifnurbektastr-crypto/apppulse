#pragma once
// -----------------------------------------------------------------------------
// PlacesTab - "Nerede kaybediliyor?" sekmesi (Tampon 18d)
// -----------------------------------------------------------------------------
// Kaybın sistemdeki YERİ: modül × ekran / iş türü (ajanın eşlediği ekranlar ya da CSV'deki
// is_turu). Grafik solda (en çok kaybettiren yer en üstte), tablo sağda (deneme sayısı, dönem
// kaybı, yıllık kayıp, pay ve o yerde kayıp alan sorunlar).
//
// KVKK (kullanıcının açık şartı): Kişi bazında HİÇBİR ŞEY gösterilmez; rakamlar yer bazında
// toplanır. Sınıflandırılmamış kayıp da yerine yazılır (nedeni bilinmese de yeri bellidir);
// bu yüzden yerlerin toplamı yıllık kayıp kartıyla aynıdır.

#include "ui/IDashboardView.h"

#include <QWidget>

class QLabel;
class QTableWidget;

namespace apppulse::ui {

class RankedBarChart;

class PlacesTab : public QWidget, public IDashboardView {
public:
    explicit PlacesTab(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

private:
    RankedBarChart* chart_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* summary_ = nullptr;
};

} // namespace apppulse::ui
