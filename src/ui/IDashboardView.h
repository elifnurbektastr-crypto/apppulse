#pragma once
// -----------------------------------------------------------------------------
// IDashboardView - panel verisini gösteren her ekran parçasının arayüzü (Tampon 16)
// -----------------------------------------------------------------------------
// Neden bir arayüz? MainWindow eskiden ekranın HER parçasını tek tek dolduruyordu (1.284
// satırlık "her şeyi bilen sınıf"). Artık her parça (sekme, kartlar, öncelik tablosu) bu
// arayüzü uygular; MainWindow yeniden hesaplayınca listeyi dolaşıp hepsine AYNI veriyi verir:
//
//     for (IDashboardView* view : views_) view->showData(data);
//
// Bu bir çok biçimlilik (polymorphism) örneğidir: MainWindow hangi parçanın ne çizdiğini
// bilmez. Yeni bir sekme eklemek için MainWindow'un refresh()'ine dokunmak gerekmez.
// Aynı kalıp uygulamada da var: IBaselineCalculator, IPrioritizationStrategy, ICostCalculator.
//
// Neden QWidget'tan türemiyor? Arayüz yalnızca sözleşmedir (davranış); ekran parçası olmak
// (QWidget) ayrı bir şeydir. Parçalar ikisinden de türer: class IssuesTab : public QWidget,
// public IDashboardView. Qt kuralı: QObject soyundan gelen taban sınıf İLK yazılır.
// Alternatif: Her parçayı tek tek çağırmak (daha basit; ama yeni parça = MainWindow değişikliği).

#include "application/DashboardService.h"

namespace apppulse::ui {

class IDashboardView {
public:
    virtual ~IDashboardView() = default;

    // Son hesaplanan panel verisini göster. Parça hesap YAPMAZ; yalnızca biçimler ve çizer.
    virtual void showData(const application::DashboardData& dashboard) = 0;

protected:
    // Arayüzün kendisi oluşturulamaz/kopyalanamaz; yalnızca türeyen sınıflar kullanır.
    IDashboardView() = default;
    IDashboardView(const IDashboardView&) = delete;
    IDashboardView& operator=(const IDashboardView&) = delete;
};

} // namespace apppulse::ui
