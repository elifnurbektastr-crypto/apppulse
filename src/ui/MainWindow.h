#pragma once
// -----------------------------------------------------------------------------
// MainWindow - AppPulse panelinin ana penceresi
// -----------------------------------------------------------------------------
// Pencere YALNIZCA şunları görür:
//   - application::DashboardService  (tüm rakamlar buradan; pencere hesap yapmaz)
//   - domain::IAssumptionsRepository (varsayımları okumak/kaydetmek için ARAYÜZ)
//   - domain::IIssueRepository       (kök neden değişikliği için; işi application::reclassifyIssue yapar)
//   - domain::IStructureRepository   (yatırım tutarı için; işi application::updateInvestmentCost yapar)
// SQLite, simülatör gibi somut sınıfları bilmez; onlar main.cpp'de (kompozisyon
// kökü) oluşturulup buraya arayüz olarak verilir. Panel, Bölüm 5'teki
// "ui -> application" kuralına uyar ve iş kuralı içermez.
//
// Qt notları:
//   - QMainWindow'dan KALITIM: Qt'nin pencere sınıfını genişletmenin standart yolu.
//   - Q_OBJECT: Qt'nin sinyal/slot sistemi için gerekli makro (moc işler).
//   - Alt bileşenler (QLabel, QTableWidget...) ham işaretçiyle tutulur ama
//     SİLİNMEZ: Qt'de bir bileşen "ebeveyn"ine (parent) bağlandığında, ebeveyn
//     yok olurken çocuklarını da siler. Bu Qt'nin kendi sahiplik modelidir;
//     unique_ptr kullanmak çifte silmeye yol açardı.

#include "application/DashboardService.h"
#include "application/EscapeCheckService.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"
#include "domain/IAssumptionsRepository.h"
#include "domain/IIssueRepository.h"
#include "domain/IStructureRepository.h"

#include <QMainWindow>
#include <QString>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;
class QTableWidget;

namespace apppulse::ui {

class RankedBarChart;
class DivergingRangeChart;
class WeeklyTrendChart;

// Panelin hangi veriyi gösterdiği (başlık şeridi ve hesap parametreleri).
struct DataIdentity {
    std::int64_t organizationId = 0;
    std::int64_t applicationId = 0;
    QString organizationName;
    QString applicationName;
    QString sourceName;
    bool simulated = false;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    // regenerate: "Demo verisini yeniden oluştur" için main.cpp'nin verdiği işlev.
    // Boşsa menüde bu seçenek gösterilmez. std::function sayesinde pencere,
    // demo verisinin NASIL oluşturulduğunu (simülatör, SQLite) bilmez.
    MainWindow(const application::DashboardService& dashboard,
               domain::IAssumptionsRepository& assumptions,
               domain::IIssueRepository& issues,
               domain::IStructureRepository& structure,
               application::EscapeCheckService& escapes,   // Tampon 8: şüpheli kaçış soruları
               DataIdentity identity,
               domain::DateTime periodStart, domain::DateTime periodEnd,
               std::function<DataIdentity()> regenerate,
               QWidget* parent = nullptr);

private:
    // Kurulum (yalnızca kurucuda bir kez)
    void buildUi();
    void buildMenu();

    // Veri -> ekran
    void reloadModules();        // modül seçim kutusunu doldurur
    void loadAssumptionsForm();  // varsayım alanlarını depodan doldurur
    void refresh();              // tüm rakamları yeniden hesaplayıp gösterir

    // Kullanıcı eylemleri
    void saveAssumptions();
    void regenerateDemo();
    void changeRootCause(std::int64_t issueId, domain::RootCause cause);
    void showImpactTrend(int row);   // önce/sonra tablosunda seçilen iyileştirmenin haftalık grafiği
    void exportPriorityCsv();        // Dosya menüsü: ekrandaki öncelik listesini CSV'ye yazar
    void showEscapeSummary(const std::vector<std::int64_t>& moduleIds);   // kimliksiz toplu kaçış özeti
    void openEmployeeScreen();                                            // Dosya menüsü: çalışan ekranı (simülasyon)

    // Tampon 10: Geri bildirim. Formdaki değerler kayıtlı olanlardan farklı mı? (uyarıyı gösterir/gizler)
    void updateUnsavedState();
    // Formdaki değerlerden kurulmuş varsayımlar (kayıtlı olanın üzerine). Varsayım yoksa boş.
    std::optional<domain::Assumptions> formAssumptions() const;
    void updateSortIndicator();   // öncelik tablosunda sıralanan sütunun başlığında ok
    // Tampon 14b: Filtrede seçili modül (boş = tüm modüller) ve onun kayıtlı yıllık işlem sayısı.
    std::optional<std::int64_t> selectedModuleId() const;
    std::optional<double> storedAnnualVolume() const;
    void loadAnnualVolumeField();   // alanı seçili modülün kayıtlı değeriyle doldurur (yoksa kapatır)

    void showError(const QString& title, const QString& message);

    const application::DashboardService& dashboard_;
    domain::IAssumptionsRepository& assumptions_;
    domain::IIssueRepository& issues_;
    domain::IStructureRepository& structure_;
    application::EscapeCheckService& escapes_;
    DataIdentity identity_;
    domain::DateTime periodStart_;
    domain::DateTime periodEnd_;
    std::function<DataIdentity()> regenerate_;

    // Bileşenler (sahibi Qt ebeveyn zinciri; yukarıdaki nota bakın)
    QLabel* banner_ = nullptr;
    QLabel* annualLossValue_ = nullptr;
    QLabel* annualLossNote_ = nullptr;
    QLabel* periodLossValue_ = nullptr;
    QLabel* reliabilityValue_ = nullptr;
    QLabel* unclassifiedValue_ = nullptr;
    QLabel* leakageValue_ = nullptr;
    QLabel* leakageNote_ = nullptr;
    QLineEdit* investment_ = nullptr;
    QLineEdit* annualVolume_ = nullptr;   // Tampon 14b: seçili modülün yıllık işlem sayısı
    QComboBox* moduleFilter_ = nullptr;
    QComboBox* sortOrder_ = nullptr;
    QTableWidget* priorityTable_ = nullptr;
    QTableWidget* expensiveTable_ = nullptr;
    QTableWidget* rootCauseTable_ = nullptr;
    QTableWidget* impactTable_ = nullptr;
    RankedBarChart* rootCauseChart_ = nullptr;
    DivergingRangeChart* netBenefitChart_ = nullptr;
    WeeklyTrendChart* impactTrendChart_ = nullptr;
    // Son hesaplanan önce/sonra sonuçları: tabloda satır seçilince grafik buradan çizilir
    // (yeniden hesaplamaya gerek yok).
    std::vector<application::InterventionImpact> interventions_;
    // Son hesaplanan panel verisi ve varsayımlar: CSV dışa aktarma ekrandakini yazar.
    std::optional<application::DashboardData> lastView_;
    std::optional<domain::Assumptions> lastAssumptions_;

    // Tampon 8: "Kaçış teyitleri" sekmesi. Onaylı tasarım: yönetici KİMLİK GÖRMEZ; bu
    // pencere yalnızca toplu özeti (EscapeSummary) alır. Kimlikli sorular yalnızca çalışan
    // ekranında (EmployeeEscapeDialog) ve yalnızca o çalışan için gösterilir.
    // Tampon 10: Kaydedilmemiş değişiklik uyarısı (kaydet düğmesinin üstünde).
    QLabel* unsavedLabel_ = nullptr;
    QPushButton* saveButton_ = nullptr;

    QTabWidget* insights_ = nullptr;
    int escapeTabIndex_ = -1;
    QTableWidget* escapeSummaryTable_ = nullptr;
    std::vector<std::int64_t> shownModules_;   // son yenilemede seçili modüller (çalışan ekranı için)
    QLabel* nonTechnicalLabel_ = nullptr;
    QDoubleSpinBox* hourlyCost_ = nullptr;
    QDoubleSpinBox* slownessThreshold_ = nullptr;
    QDoubleSpinBox* confidenceDelta_ = nullptr;
    // kAllDataSources sırasında; boyut listeden gelir (yeni kaynak eklenince kendiliğinden büyür).
    std::array<QDoubleSpinBox*, domain::kAllDataSources.size()> weights_{};
};

} // namespace apppulse::ui
