#pragma once
// -----------------------------------------------------------------------------
// MainWindow - AppPulse panelinin ana penceresi
// -----------------------------------------------------------------------------
// Pencere YALNIZCA şunları görür:
//   - application::DashboardService  (tüm rakamlar buradan; pencere hesap yapmaz)
//   - domain::IAssumptionsRepository (rakamları hangi varsayımlarla hesaplayacağı; formu AssumptionsPanel yönetir)
//   - domain::IIssueRepository       (kök neden değişikliği için; işi application::reclassifyIssue yapar)
//   - domain::IStructureRepository   (AssumptionsPanel'e verilir: yatırım tutarı, yıllık işlem sayısı)
//
// Tampon 16: Pencere artık ekranın her parçasını kendisi çizmez. Her bölüm kendi sınıfıdır
// (SummaryCards, PriorityTable, IssuesTab, NetBenefitTab, RootCauseTab, ImpactTab, EscapeTab,
// AssumptionsPanel). Pencere parçaları yerleştirir, refresh()'te hepsine aynı veriyi verir
// (IDashboardView) ve parçalardan gelen sinyalleri yönetir (kök neden, kaydetme, kaçış sayısı).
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

#include "application/AnalysisPeriod.h"
#include "application/DashboardService.h"
#include "application/EscapeCheckService.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"
#include "domain/IAssumptionsRepository.h"
#include "domain/IIssueRepository.h"
#include "domain/IStructureRepository.h"

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QAction;
class QComboBox;
class QDialog;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QTabWidget;
class QTableWidget;

namespace apppulse::ui {

class AssumptionsPanel;
class IDashboardView;
class OverviewPage;

// Panelin hangi veriyi gösterdiği (başlık şeridi ve hesap parametreleri).
struct DataIdentity {
    std::int64_t organizationId = 0;
    std::int64_t applicationId = 0;
    QString organizationName;
    QString applicationName;
    QString sourceName;
    bool simulated = false;   // SİMÜLE VERİ etiketi (Bölüm 10): demo ya da SIMULE_VERI.txt işaretli klasör
    bool isDemo = false;      // Tampon 19c: demo verisi mi? ("Demo verisine dön" yalnızca demo DEĞİLKEN açık)
    // Analiz dönemi [başlangıç, bitiş). Tampon 17c: Veri kaynağına aittir (demo: Kasım 2026;
    // içe aktarılan veri: verideki son tam ay), bu yüzden kimlikle birlikte değişir.
    domain::DateTime periodStart = domain::DateTime(2000, 1, 1);
    domain::DateTime periodEnd = domain::DateTime(2000, 1, 2);
    bool fullMonthPeriod = true;   // false: veride tam ay yok, dönem verinin tamamı (başlıkta uyarı)
};

// Tampon 17c: CSV içe aktarmanın sonucu. Başarılıysa identity dolu; değilse errors dolu ve
// hiçbir şey eklenmemiştir (ya hepsi ya hiçbiri).
struct ImportOutcome {
    std::optional<DataIdentity> identity;
    QStringList errors;     // kullanıcıya gösterilecek ilk hatalar (satır numarasıyla)
    int totalErrors = 0;    // toplam hata sayısı (gösterilenden fazla olabilir)
    QString summary;        // "3 deneme, 2 modül, 2 sorun (1'i varsayılanla)"
};

// Veri kaynağıyla ilgili işler main.cpp'de (kompozisyon kökü) yapılır; pencere yalnızca
// çağırır. Böylece pencere SQLite'ı, simülatörü ya da CSV okuyucuyu bilmez.
// Tampon 21c: Veritabanındaki bir veri kaynağı (demo, CSV, ajan) — panelin "Veri kaynağı" listesi.
struct DataSourceEntry {
    DataIdentity identity;                         // dönemi: kaynağın son tam ayı (demo: demo dönemi)
    QString label;                                 // listede görünen ad
    std::optional<domain::DateTime> firstAttempt;  // dönem listesi bu aralıktan (deneme yoksa boş)
    std::optional<domain::DateTime> lastAttempt;
    std::int64_t attemptCount = 0;
};

struct DataSourceActions {
    std::function<DataIdentity()> regenerateDemo;   // "Demo verisini yeniden oluştur" (boşsa menüde yok)
    std::function<DataIdentity()> showDemo;         // "Demo verisine dön"
    // "CSV'den veri yükle": klasör + varsayımları kopyalanacak kurum (panelde o an gösterilen).
    std::function<ImportOutcome(const QString& folder, std::int64_t copyAssumptionsFrom)> importFolder;
    // Tampon 18d: "Ajan günlüklerini yükle": ortak klasördeki <kod>.csv günlükleri (+ isteğe bağlı sorunlar.csv).
    std::function<ImportOutcome(const QString& folder, std::int64_t copyAssumptionsFrom)> importAgentFolder;
    // Tampon 20c: "Uygulandı olarak işaretle": iyileştirme kaydı + sorun çözüldü (tek işlemde). Kural
    // ihlalinde istisna fırlatır (mesajı kullanıcıya gösterilir), hiçbir şey yazılmaz.
    std::function<void(std::int64_t issueId, const domain::DateTime& appliedAt, const QString& note)> markFixApplied;
    // Tampon 21c: kayıtlı veri kaynakları ve silme (demo silinemez; istisna fırlatır).
    std::function<std::vector<DataSourceEntry>()> listSources;
    std::function<void(std::int64_t organizationId)> deleteSource;
    QString importStartFolder;   // klasör seçim penceresinin açılacağı yer (data/import)
};

struct AppSettings;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    // actions: Demo yenileme, demoya dönme ve CSV içe aktarma için main.cpp'nin verdiği işlevler.
    // std::function sayesinde pencere, verinin NASIL üretildiğini/okunduğunu bilmez.
    MainWindow(const application::DashboardService& dashboard,
               domain::IAssumptionsRepository& assumptions,
               domain::IIssueRepository& issues,
               domain::IStructureRepository& structure,
               application::EscapeCheckService& escapes,   // Tampon 8: şüpheli kaçış soruları
               DataIdentity identity,
               DataSourceActions actions,
               const AppSettings& settings,   // Tampon 21e: görünüm, gizli kartlar, Ayarlar sayfası
               QWidget* parent = nullptr);

    // Tampon 19a (geliştirici aracı): Her sayfayı PNG olarak kaydeder (sayfa_1.png ...). Panel ekranda
    // görünmeden çizilir; belge ve kontrol için, kullanıcının ekranına dokunmadan. main.cpp: --ekran-goruntusu.
    void saveScreenshots(const QString& folder);

private:
    // Kurulum (yalnızca kurucuda bir kez)
    void buildUi();
    void buildMenu();

    // Veri -> ekran
    void reloadModules();        // modül seçim kutusunu doldurur
    // Tüm rakamları yeniden hesaplayıp gösterir. withTrend: Genel bakışın haftalık eğilimi ve önceki dönem de
    // yeniden hesaplansın mı? (Tampon 19a) Yalnızca sıralama değişince gerekmez: o, kaybı değiştirmez.
    void refresh(bool withTrend = true);
    void showPage(int index);    // Tampon 19a: sol menüden sayfa seçimi
    // Tampon 21c: veri kaynağı ve dönem seçimi
    void reloadSources();        // listeyi veritabanından yeniden okur, gösterileni seçer
    void reloadPeriods();        // gösterilen kaynağın aylarını listeler, gösterilen dönemi seçer
    void deleteCurrentSource();  // Dosya -> Bu veri kaynağını sil…
    void explainAnnualLoss();    // Tampon 20a: yıllık kaybın adım adım dökümü (son hesaptan)
    std::unique_ptr<QDialog> createExplainDialog();   // son hesap yoksa boş

    // Kullanıcı eylemleri
    void regenerateDemo();
    // Tampon 17c / 18d: Dosya -> CSV'den veri yükle / Ajan günlüklerini yükle (aynı akış, farklı okuyucu).
    enum class ImportKind { Csv, Agent };
    void importFolder(ImportKind kind);
    void returnToDemo();         // Tampon 17c: Dosya -> Demo verisine dön
    void recordFix();            // Tampon 20c: Kararlar -> "Uygulandı olarak işaretle…"
    void applyIdentity(DataIdentity identity);   // veri kaynağı değişti: formu, filtreyi ve rakamları yenile
    void changeRootCause(std::int64_t issueId, domain::RootCause cause);
    // Tampon 21a: maliyet / oran düzeltildi -> kaydet, yeniden hesapla, "önce → sonra" yaz.
    void changeEconomics(std::int64_t issueId, std::optional<double> solutionCost, std::optional<double> ratio);
    // Tampon 16c: Varsayımlar kaydedildi -> yeniden hesapla, "önce → sonra" mesajını yaz.
    void showSaveResult(const QStringList& changes, bool hadPrevious);
    void exportPriorityCsv();
    void exportManagerReport();   // Tampon 21f: Dosya -> Yönetici raporu (PDF)        // Dosya menüsü: ekrandaki öncelik listesini CSV'ye yazar
    void openEmployeeScreen();                                            // Dosya menüsü: çalışan ekranı (simülasyon)

    // Filtrede seçili modül (boş = tüm modüller).
    std::optional<std::int64_t> selectedModuleId() const;

    void showError(const QString& title, const QString& message);

    const application::DashboardService& dashboard_;
    domain::IAssumptionsRepository& assumptions_;
    domain::IIssueRepository& issues_;
    domain::IStructureRepository& structure_;
    application::EscapeCheckService& escapes_;
    DataIdentity identity_;
    DataSourceActions actions_;
    QAction* returnToDemoAction_ = nullptr;   // yalnızca içe aktarılan veri gösterilirken açık
    int impactPageIndex_ = 0;                 // Tampon 20c: kayıttan sonra Önce / sonra sayfasına geçilir

    // Bileşenler (sahibi Qt ebeveyn zinciri; yukarıdaki nota bakın)
    // Tampon 19a: Üst çubuk (sayfa adı, kaynak, dönem, SİMÜLE VERİ etiketi) ve sol menülü sayfalar.
    QLabel* pageTitle_ = nullptr;
    QLabel* pageSubtitle_ = nullptr;
    QLabel* simulatedChip_ = nullptr;
    QComboBox* sourceBox_ = nullptr;   // Tampon 21c: veri kaynağı
    QComboBox* periodBox_ = nullptr;   // Tampon 21c: dönem (ay)
    std::vector<DataSourceEntry> sources_;
    std::vector<application::AnalysisPeriod> periodOptions_;   // periodBox_ öğeleriyle aynı sırada
    QAction* deleteSourceAction_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    std::vector<QToolButton*> navButtons_;
    QStringList pageTitles_;
    OverviewPage* overview_ = nullptr;
    QStringList hiddenCards_;    // Tampon 21e
    class SettingsPage* settingsPage_ = nullptr;
    QComboBox* moduleFilter_ = nullptr;
    QComboBox* sortOrder_ = nullptr;
    // Tampon 16: Veriyi gösteren ekran parçaları (kartlar, öncelik listesi, sekmeler). Sahipleri Qt ebeveyn zinciri;
    // bu liste yalnızca refresh()'te hepsine aynı veriyi vermek için (IDashboardView).
    std::vector<IDashboardView*> views_;
    // Son hesaplanan panel verisi ve varsayımlar: CSV dışa aktarma ekrandakini yazar.
    std::optional<application::DashboardData> lastView_;
    std::optional<domain::Assumptions> lastAssumptions_;

    AssumptionsPanel* assumptionsPanel_ = nullptr;   // Tampon 16c: varsayımlar formu ve kaydetme
};

} // namespace apppulse::ui
