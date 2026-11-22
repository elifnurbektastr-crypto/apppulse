#include "ui/MainWindow.h"

#include "application/AssumptionChanges.h"
#include "application/CsvReport.h"
#include "application/DisplayNames.h"
#include "application/RootCauseAdvisor.h"
#include "application/AnnualVolume.h"
#include "application/InvestmentLeakage.h"
#include "application/IssueClassification.h"
#include "ui/EmployeeEscapeDialog.h"
#include "ui/EscapeTab.h"
#include "ui/ImpactTab.h"
#include "ui/IssuesTab.h"
#include "ui/NetBenefitTab.h"
#include "ui/RootCauseTab.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QAction>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QDateTime>
#include <QTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QKeySequence>
#include <QSaveFile>
#include <QStandardPaths>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

#include <algorithm>
#include <exception>
#include <map>
#include <utility>

namespace apppulse::ui {

using namespace apppulse::application;
using namespace apppulse::domain;

namespace {

// Öncelik tablosu sütunları (sıra = ekrandaki sıra)
enum PriorityColumn {
    ColRank, ColStatus, ColModule, ColIssue, ColRootCause, ColAction, ColOwner, ColAnnualLoss,
    ColRatio, ColSavings, ColCost, ColNetBenefit, ColRange, ColRobustness, ColPayback, ColWarning,
    PriorityColumnCount
};

} // namespace (anonim)

MainWindow::MainWindow(const DashboardService& dashboard, IAssumptionsRepository& assumptions,
                       IIssueRepository& issues, IStructureRepository& structure, EscapeCheckService& escapes,
                       DataIdentity identity,
                       DateTime periodStart, DateTime periodEnd, std::function<DataIdentity()> regenerate,
                       QWidget* parent)
    : QMainWindow(parent)
    , dashboard_(dashboard)
    , assumptions_(assumptions)
    , issues_(issues)
    , structure_(structure)
    , escapes_(escapes)
    , identity_(std::move(identity))
    , periodStart_(periodStart)
    , periodEnd_(periodEnd)
    , regenerate_(std::move(regenerate))
{
    setWindowTitle(QStringLiteral("AppPulse — Yazılım yatırımı karar destek paneli"));
    resize(1280, 800);
    buildUi();
    buildMenu();
    reloadModules();
    loadAssumptionsForm();
    refresh();
}

void MainWindow::buildUi()
{
    auto* central = new QWidget;
    auto* root = new QVBoxLayout(central);

    // --- 1. Başlık şeridi: SİMÜLE VERİ etiketi (Bölüm 10) ---------------------
    banner_ = new QLabel;
    banner_->setStyleSheet("background: #f39c12; color: white; font-weight: bold; padding: 8px;"
                           "border-radius: 4px; font-size: 13px;");
    root->addWidget(banner_);

    // --- 2. Gösterge kartları ------------------------------------------------
    auto* cards = new QHBoxLayout;
    const CardLabels annual = addCard(cards, QStringLiteral("Yıllık kayıp (güven ağırlıklı)"),
                                      QStringLiteral("İş başına kayıp × yıllık iş sayısı"));
    annualLossValue_ = annual.value;
    annualLossNote_ = annual.note;   // İş birimi 3: altına kayıp aralığı yazılır
    periodLossValue_ = addCard(cards, QStringLiteral("Dönem kaybı"),
                               QStringLiteral("Ölçülen + tahmini kayıp süre")).value;
    reliabilityValue_ = addCard(cards, QStringLiteral("Veri güvenilirliği"),
                                QStringLiteral("Ölçüme dayanan pay · güven ağırlıklı / ağırlıksız TL")).value;
    unclassifiedValue_ = addCard(cards, QStringLiteral("Sınıflandırılmamış kayıp (yıllık)"),
                                 QStringLiteral("Sorunu belirsiz: önce sınıflandırılmalı, plana girmez")).value;
    // İş birimi 5: yıllık kayıp / yatırım tutarı. Not satırı aralığı ve yatırımı gösterir.
    const CardLabels leakage = addCard(cards, QStringLiteral("Yatırım sızıntısı (yıllık)"), QString());
    leakageValue_ = leakage.value;
    leakageNote_ = leakage.note;
    root->addLayout(cards);

    // --- 3. Modül seçimi + öncelik listesi ------------------------------------
    auto* filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel(QStringLiteral("Modül:")));
    moduleFilter_ = new QComboBox;
    moduleFilter_->setMinimumWidth(220);
    filterRow->addWidget(moduleFilter_);
    filterRow->addSpacing(24);

    // İş birimi 4: sıralama ölçütü. "Önerilir" etiketinin anlamı ölçütten bağımsız.
    filterRow->addWidget(new QLabel(QStringLiteral("Sırala:")));
    sortOrder_ = new QComboBox;
    sortOrder_->addItem(QStringLiteral("Net fayda (ilk yıl)"), static_cast<int>(PriorityOrder::NetBenefit));
    sortOrder_->addItem(QStringLiteral("Geri ödeme süresi (kısa önce)"), static_cast<int>(PriorityOrder::Payback));
    filterRow->addWidget(sortOrder_);
    filterRow->addStretch();
    root->addLayout(filterRow);

    auto* priorityBox = new QGroupBox(QStringLiteral("Öncelik listesi"));
    auto* priorityLayout = new QVBoxLayout(priorityBox);
    priorityTable_ = createTable({QStringLiteral("#"), QStringLiteral("Durum"), QStringLiteral("Modül"),
                                  QStringLiteral("Sorun"), QStringLiteral("Kök neden (değiştirilebilir)"),
                                  QStringLiteral("Önerilen aksiyon"), QStringLiteral("Sorumlu"),
                                  QStringLiteral("Yıllık kayıp"), QStringLiteral("Oran"),
                                  QStringLiteral("Yıllık tasarruf"), QStringLiteral("Çözüm maliyeti"),
                                  QStringLiteral("Net fayda"), QStringLiteral("Senaryo aralığı"),
                                  QStringLiteral("Sağlamlık"), QStringLiteral("Geri ödeme"),
                                  QStringLiteral("Uyarı")});
    priorityTable_->horizontalHeaderItem(ColPayback)->setToolTip(
        QStringLiteral("Çözüm maliyeti / aylık tasarruf (beklenen senaryo). Yaklaşık: paranın zaman "
                       "değeri hesaba katılmaz. Senaryo aralığı için hücrenin üzerine gelin."));
    // Kısa başlık + açıklama ipucu: Sütun sayısı arttıkça uzun başlıklar asıl bilgiyi
    // (sorun adı) sıkıştırıyordu.
    priorityTable_->horizontalHeaderItem(ColNetBenefit)->setToolTip(
        QStringLiteral("Beklenen senaryoda ilk yıl net fayda = yıllık kayıp × oran − çözüm maliyeti"));
    priorityTable_->horizontalHeaderItem(ColRange)->setToolTip(
        QStringLiteral("Kötümser … iyimser senaryoda net fayda (ayrıntı için hücrenin üzerine gelin)"));
    priorityTable_->horizontalHeaderItem(ColRobustness)->setToolTip(
        QStringLiteral("Sağlam: her senaryoda kârlı · Varsayıma bağlı: kötümserde zarar · "
                       "Yalnızca iyimserde kârlı · Kârlı değil"));
    priorityLayout->addWidget(priorityTable_);
    auto* formula = new QLabel(QStringLiteral(
        "Net fayda = yıllık kayıp × giderilebilir oran − çözüm maliyeti. "
        "En pahalı sorun en öncelikli olmayabilir: ucuz ve etkili çözümler öne çıkar. "
        "Kök neden önceliği değil, önerilen aksiyonu belirler.\n"
        "Senaryolar: güven katsayıları ± delta ve oran düşük/yüksek. Kötümser, ikisinin birlikte kötü "
        "gittiği durumdur: bir olasılık değil, kötü durum sınırıdır."));
    formula->setStyleSheet("color: #666; font-size: 11px;");
    priorityLayout->addWidget(formula);
    root->addWidget(priorityBox, 3);   // 3: dikeyde en çok yeri bu alan alsın

    // --- 4. Alt satır: sekmeler (sorunlar | kök neden | önce/sonra) | varsayımlar ---
    // Neden sekme? Her yeni çözümleme (İş birimi 2, Tampon, ileride grafikler) yan yana
    // bir kutu daha ekleyince ekran sığmıyordu. Sekmeler alanı paylaştırır; varsayımlar
    // formu her zaman görünür kalır (rakamları değiştiren şey o).
    auto* bottom = new QHBoxLayout;
    auto* insights = new QTabWidget;

    // Tampon 16a: Her sekme kendi sınıfı (IDashboardView); MainWindow yalnızca yerleştirir.
    auto* issuesTab = new IssuesTab;
    auto* netBenefitTab = new NetBenefitTab;
    auto* rootCauseTab = new RootCauseTab;
    auto* impactTab = new ImpactTab;
    auto* escapeTab = new EscapeTab(escapes_);
    insights->addTab(issuesTab, QStringLiteral("Sorunlar (yıllık kayba göre)"));
    insights->addTab(netBenefitTab, QStringLiteral("Net fayda"));
    insights->addTab(rootCauseTab, QStringLiteral("Kök nedene göre kayıp"));
    insights->addTab(impactTab, QStringLiteral("Önce / sonra"));
    const int escapeTabIndex = insights->addTab(escapeTab, QStringLiteral("Kaçış teyitleri"));
    views_ = {issuesTab, netBenefitTab, rootCauseTab, impactTab, escapeTab};

    // Sekme adı sekme çubuğuna ait: Kaçış sekmesi yalnızca bekleyen SAYIYI bildirir (karar 3).
    connect(escapeTab, &EscapeTab::pendingCountChanged, this, [insights, escapeTabIndex](int pending) {
        insights->setTabText(escapeTabIndex, pending == 0
                                                 ? QStringLiteral("Kaçış teyitleri")
                                                 : QStringLiteral("Kaçış teyitleri (%1 bekliyor)").arg(pending));
    });

    bottom->addWidget(insights, 2);

    auto* assumptionsBox = new QGroupBox(QStringLiteral("Varsayımlar (bilimsel sabit değil, değiştirilebilir)"));
    auto* form = new QFormLayout(assumptionsBox);
    hourlyCost_ = new QDoubleSpinBox;
    hourlyCost_->setRange(0.0, 100000.0);
    hourlyCost_->setDecimals(0);
    hourlyCost_->setSingleStep(25.0);
    hourlyCost_->setSuffix(QStringLiteral(" TL/saat"));
    form->addRow(QStringLiteral("Saatlik maliyet:"), hourlyCost_);

    slownessThreshold_ = new QDoubleSpinBox;
    slownessThreshold_->setRange(1.0, 5.0);
    slownessThreshold_->setDecimals(2);
    slownessThreshold_->setSingleStep(0.05);
    slownessThreshold_->setPrefix(QStringLiteral("× "));
    form->addRow(QStringLiteral("Yavaşlık eşiği:"), slownessThreshold_);

    confidenceDelta_ = new QDoubleSpinBox;
    confidenceDelta_->setRange(0.0, 0.5);   // Assumptions kuralı: 0 - 0,5
    confidenceDelta_->setDecimals(2);
    confidenceDelta_->setSingleStep(0.05);
    confidenceDelta_->setPrefix(QStringLiteral("± "));
    confidenceDelta_->setToolTip(QStringLiteral("Senaryo aralığının genişliği: kötümser/iyimser senaryoda "
                                                "her güven katsayısından çıkarılan/eklenen pay"));
    form->addRow(QStringLiteral("Güven payı (senaryo):"), confidenceDelta_);

    // İş birimi 5: Yatırım tutarı. Boş bırakılabilir ("bilinmiyor"): Bu yüzden sayı kutusu
    // (her zaman bir sayı gösterir) yerine metin alanı.
    investment_ = new QLineEdit;
    investment_->setPlaceholderText(QStringLiteral("boş = bilinmiyor (örn. 2.500.000)"));
    investment_->setToolTip(QStringLiteral("Yazılıma yapılan tek seferlik yatırım (TL). Girilmezse "
                                           "yatırım sızıntısı gösterilmez."));
    form->addRow(QStringLiteral("Yatırım tutarı (TL):"), investment_);

    // Tampon 14b (S4): Seçili modülün yıllık işlem sayısı. Modüle ait olduğu için yalnızca
    // filtrede tek modül seçiliyken açık; boş = bilinmiyor (veriden tahmin edilir).
    annualVolume_ = new QLineEdit;
    annualVolume_->setToolTip(QStringLiteral(
        "Bu modülde yılda kaç iş yapılıyor (ERP raporlarından). Girilirse yıllık kayıp "
        "\"iş başına kayıp × bu sayı\" ile hesaplanır; boşsa sayı verideki geçmişten tahmin edilir. "
        "Kısa veride (bir yıldan az) yoğun ya da sakin bir ay yılı yanıltabilir."));
    form->addRow(QStringLiteral("Yıllık işlem sayısı:"), annualVolume_);

    // Güven katsayıları iki sütunlu ızgarada: Tampon 8'de 5. kaynak eklenince tek sütun
    // alt alanı uzatıp üstteki öncelik tablosunu sıkıştırıyordu.
    auto* weightsGrid = new QGridLayout;
    weightsGrid->setContentsMargins(0, 0, 0, 0);
    for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
        weights_[i] = new QDoubleSpinBox;
        weights_[i]->setRange(0.0, 1.0);
        weights_[i]->setDecimals(2);
        weights_[i]->setSingleStep(0.05);
        const int row = static_cast<int>(i / 2);
        const int column = static_cast<int>(i % 2) * 2;
        auto* label = new QLabel(dataSourceLabel(kAllDataSources[i]) + ':');
        weightsGrid->addWidget(label, row, column);
        weightsGrid->addWidget(weights_[i], row, column + 1);
    }
    form->addRow(new QLabel(QStringLiteral("<b>Güven katsayıları</b> (0–1)")));
    form->addRow(weightsGrid);
    // Tampon 10 (karar 2): Değer değişti ama kaydedilmedi -> rakamlar ESKİ varsayımlarla.
    // Bunu söyleyen bir şey olmazsa kullanıcı "değiştirdim ama hiçbir şey olmadı" sanar.
    unsavedLabel_ = new QLabel(QStringLiteral("● Kaydedilmemiş değişiklik var: rakamlar henüz eski varsayımlarla."));
    unsavedLabel_->setWordWrap(true);
    unsavedLabel_->setStyleSheet("color: #b45309; font-weight: bold;");   // koyu turuncu: dikkat (metin + simge)
    unsavedLabel_->setVisible(false);
    form->addRow(unsavedLabel_);
    saveButton_ = new QPushButton(QStringLiteral("Kaydet ve yeniden hesapla"));
    form->addRow(saveButton_);
    bottom->addWidget(assumptionsBox, 1);

    root->addLayout(bottom, 2);
    setCentralWidget(central);   // pencere, central'ın (ve tüm çocuklarının) sahibi olur

    // --- Sinyal/slot bağlantıları -------------------------------------------
    // connect(gönderen, sinyal, alıcı, işlev): "Bu olay olunca şunu çalıştır."
    // Lambda kullanıyoruz; this'i yakalıyor. Pencere yok olunca bağlantı da kopar.
    connect(saveButton_, &QPushButton::clicked, this, [this] { saveAssumptions(); });

    // Tampon 10 (karar 4): Her eylemin kendi mesajı. Mesaj refresh'ten SONRA yazılır: refresh
    // durum çubuğuna "Hesaplandı …" yazar; eylem mesajı onun üzerine gelir, ezilmez.
    connect(moduleFilter_, &QComboBox::currentIndexChanged, this, [this](int) {
        loadAnnualVolumeField();   // Tampon 14b: alan seçili modüle ait
        refresh();
        const std::size_t count = lastView_ ? lastView_->priorities.size() : 0;
        statusBar()->showMessage(QStringLiteral("Filtre: %1 (%2 sorun). Göstergeler ve sızıntı bu seçime göre.")
                                     .arg(moduleFilter_->currentText())
                                     .arg(count));
    });
    connect(sortOrder_, &QComboBox::currentIndexChanged, this, [this](int) {
        refresh();
        const auto order = static_cast<PriorityOrder>(sortOrder_->currentData().toInt());
        statusBar()->showMessage(order == PriorityOrder::Payback
            ? QStringLiteral("Sıralandı: geri ödeme süresine göre (en hızlı geri ödenen üstte). "
                             "\"ÖNERİLİR\" etiketleri değişmez.")
            : QStringLiteral("Sıralandı: ilk yıl net faydaya göre (en yüksek üstte). "
                             "\"ÖNERİLİR\" etiketleri değişmez."));
    });

    // Kaydedilmemiş değişiklik: formdaki her alan değişince denetlenir.
    for (QDoubleSpinBox* box : {hourlyCost_, slownessThreshold_, confidenceDelta_}) {
        connect(box, &QDoubleSpinBox::valueChanged, this, [this](double) { updateUnsavedState(); });
    }
    for (QDoubleSpinBox* box : weights_) {
        connect(box, &QDoubleSpinBox::valueChanged, this, [this](double) { updateUnsavedState(); });
    }
    connect(investment_, &QLineEdit::textChanged, this, [this](const QString&) { updateUnsavedState(); });
    connect(annualVolume_, &QLineEdit::textChanged, this, [this](const QString&) { updateUnsavedState(); });

    // Tampon 10 (karar 3): Sıralanan sütunun başlığında ok (updateSortIndicator). Başlığa
    // tıklamak sıralamayı DEĞİŞTİRMEZ (sıralamayı "Sırala" kutusu yapar); tıklama kapalı.
    priorityTable_->horizontalHeader()->setSectionsClickable(false);
}

void MainWindow::updateSortIndicator()
{
    // Neden Qt'nin kendi sıralama işareti (setSortIndicator) değil? O, ok için BÜTÜN sütun
    // başlıklarında yer ayırıyor; tablo genişleyip sağdaki sütunlar ekrandan taşıyordu.
    // Ok yalnızca sıralanan sütunun başlık metnine eklenir.
    const auto order = static_cast<PriorityOrder>(sortOrder_->currentData().toInt());
    const bool byPayback = order == PriorityOrder::Payback;
    // Net fayda büyükten küçüğe (▼), geri ödeme kısadan uzuna (▲).
    priorityTable_->horizontalHeaderItem(ColNetBenefit)
        ->setText(byPayback ? QStringLiteral("Net fayda") : QStringLiteral("Net fayda ▼"));
    priorityTable_->horizontalHeaderItem(ColPayback)
        ->setText(byPayback ? QStringLiteral("Geri ödeme ▲") : QStringLiteral("Geri ödeme"));
}

std::optional<Assumptions> MainWindow::formAssumptions() const
{
    std::optional<Assumptions> stored = assumptions_.findByOrganization(identity_.organizationId);
    if (!stored.has_value()) {
        return std::nullopt;
    }
    try {
        // Kutuların aralıkları Assumptions kurallarıyla aynı; yine de kural setter'da denetlenir.
        stored->setHourlyCost(hourlyCost_->value());
        stored->setSlownessThreshold(slownessThreshold_->value());
        stored->setConfidenceDelta(confidenceDelta_->value());
        for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
            stored->setConfidenceWeight(kAllDataSources[i], weights_[i]->value());
        }
    } catch (const std::exception&) {
        return std::nullopt;
    }
    return stored;
}

void MainWindow::updateUnsavedState()
{
    if (unsavedLabel_ == nullptr || saveButton_ == nullptr) {
        return;   // kurulum sırasında (form henüz tamamlanmadı)
    }
    const std::optional<Assumptions> stored = assumptions_.findByOrganization(identity_.organizationId);
    const std::optional<Assumptions> form = formAssumptions();
    const std::optional<Application> application = structure_.findApplication(identity_.applicationId);
    const std::optional<double> storedInvestment = application ? application->investmentCost() : std::nullopt;
    bool investmentOk = false;
    const std::optional<double> formInvestment = parseAmount(investment_->text(), investmentOk);

    bool volumeOk = true;
    const std::optional<double> formVolume =
        annualVolume_->isEnabled() ? parseAmount(annualVolume_->text(), volumeOk) : storedAnnualVolume();

    bool unsaved = !investmentOk || !volumeOk;   // sayı olmayan metin de kaydedilmemiş (ve geçersiz) bir değişikliktir
    if (stored && form && investmentOk && volumeOk) {
        unsaved = !describeAssumptionChanges(*stored, *form, storedInvestment, formInvestment).empty()
               || describeAnnualVolumeChange("", storedAnnualVolume(), formVolume).has_value();
    }
    unsavedLabel_->setVisible(unsaved);
    QFont font = saveButton_->font();
    font.setBold(unsaved);
    saveButton_->setFont(font);
}

void MainWindow::buildMenu()
{
    QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("&Dosya"));
    if (regenerate_) {
        QAction* regenerate = fileMenu->addAction(QStringLiteral("Demo verisini &yeniden oluştur"));
        connect(regenerate, &QAction::triggered, this, [this] { regenerateDemo(); });
        fileMenu->addSeparator();
    }
    // Tampon 7b: CSV dışa aktarma (ekranda görünen öncelik listesi).
    QAction* exportCsv = fileMenu->addAction(QStringLiteral("Öncelik listesini &CSV olarak dışa aktar…"));
    exportCsv->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    connect(exportCsv, &QAction::triggered, this, [this] { exportPriorityCsv(); });
    // Tampon 8: Soru çalışana ait; yönetici paneli cevap vermez. Bu pencere çalışan ekranını taklit eder.
    QAction* employee = fileMenu->addAction(QStringLiteral("Ç&alışan ekranı (simülasyon)…"));
    connect(employee, &QAction::triggered, this, [this] { openEmployeeScreen(); });
    fileMenu->addSeparator();
    QAction* quit = fileMenu->addAction(QStringLiteral("Çı&kış"));
    connect(quit, &QAction::triggered, this, &QWidget::close);
}

void MainWindow::reloadModules()
{
    // Doldururken her eklemede "seçim değişti" sinyali çıkmasın (gereksiz yeniden hesap).
    const QSignalBlocker blocker(moduleFilter_);   // RAII: kapsam bitince engel kalkar
    moduleFilter_->clear();
    moduleFilter_->addItem(QStringLiteral("Tüm modüller"), QVariant());   // boş veri = filtre yok
    for (const Module& module : dashboard_.modules(identity_.applicationId)) {
        moduleFilter_->addItem(toQString(module.name()), QVariant::fromValue<qlonglong>(*module.id()));
    }
}

void MainWindow::loadAssumptionsForm()
{
    const std::optional<Assumptions> stored = assumptions_.findByOrganization(identity_.organizationId);
    if (!stored.has_value()) {
        return;   // refresh() kullanıcıyı uyaracak
    }
    hourlyCost_->setValue(stored->hourlyCost());
    slownessThreshold_->setValue(stored->slownessThreshold());
    confidenceDelta_->setValue(stored->confidenceDelta());

    const std::optional<Application> application = structure_.findApplication(identity_.applicationId);
    const std::optional<double> investment = application ? application->investmentCost() : std::nullopt;
    investment_->setText(investment ? formatNumber(*investment, 0) : QString());
    for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
        weights_[i]->setValue(stored->confidenceWeight(kAllDataSources[i]));
    }
    loadAnnualVolumeField();
    updateUnsavedState();   // form kayıtlı değerlerle dolduruldu: uyarı yok
}

std::optional<std::int64_t> MainWindow::selectedModuleId() const
{
    const QVariant selected = moduleFilter_->currentData();
    if (!selected.isValid()) {
        return std::nullopt;   // "Tüm modüller"
    }
    return selected.toLongLong();
}

std::optional<double> MainWindow::storedAnnualVolume() const
{
    const std::optional<std::int64_t> moduleId = selectedModuleId();
    if (!moduleId.has_value()) {
        return std::nullopt;
    }
    const std::optional<Module> module = structure_.findModule(*moduleId);
    return module ? module->annualAttemptVolume() : std::nullopt;
}

void MainWindow::loadAnnualVolumeField()
{
    if (annualVolume_ == nullptr) {
        return;   // kurulum sırasında
    }
    const QSignalBlocker blocker(annualVolume_);   // doldurmak "kullanıcı değiştirdi" sayılmasın
    const bool moduleSelected = selectedModuleId().has_value();
    annualVolume_->setEnabled(moduleSelected);
    if (!moduleSelected) {
        annualVolume_->clear();
        annualVolume_->setPlaceholderText(QStringLiteral("önce filtreden bir modül seçin"));
        return;
    }
    annualVolume_->setPlaceholderText(QStringLiteral("boş = veriden tahmin (örn. 2.730)"));
    const std::optional<double> stored = storedAnnualVolume();
    annualVolume_->setText(stored ? formatNumber(*stored, 0) : QString());
}

void MainWindow::refresh()
{
    banner_->setText((identity_.simulated ? QStringLiteral("⚠ SİMÜLE VERİ — ") : QString())
                     + identity_.organizationName + QStringLiteral(" · ") + identity_.applicationName
                     + QStringLiteral(" · Dönem: ") + formatDate(periodStart_) + QStringLiteral(" – ")
                     + formatDate(periodEnd_.plusMinutes(-1)) + QStringLiteral(" · Kaynak: ")
                     + identity_.sourceName);

    const std::optional<Assumptions> assumptions = assumptions_.findByOrganization(identity_.organizationId);
    if (!assumptions.has_value()) {
        showError(QStringLiteral("Varsayımlar eksik"),
                  QStringLiteral("Bu kurum için saatlik maliyet girilmemiş. TL hesaplanamaz; "
                                 "önce varsayımları girip kaydedin."));
        return;
    }

    // Seçili modül (boş QVariant = tüm modüller)
    std::optional<std::int64_t> moduleId;
    const QVariant selected = moduleFilter_->currentData();
    if (selected.isValid()) {
        moduleId = selected.toLongLong();
    }

    // Adı "data" DEĞİL: QWidget'ın kendi "data" üyesini gizlerdi (uyarı C4458).
    DashboardData view;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const auto order = static_cast<PriorityOrder>(sortOrder_->currentData().toInt());
        view = dashboard_.build(identity_.applicationId, moduleId, periodStart_, periodEnd_, *assumptions, order);
        QApplication::restoreOverrideCursor();
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        showError(QStringLiteral("Hesaplama hatası"), QString::fromUtf8(e.what()));
        return;
    }

    // --- Kartlar --------------------------------------------------------------
    annualLossValue_->setText(formatTl(view.annualizedWeightedLossTl));
    // Tampon 14 (S4): Yıla çevirmede kullanılan hacim ve kaynağı; dönem tipik değilse uyarı.
    const QString volumeNote = toQString(annualVolumeNote(view.volumes));
    annualLossNote_->setText(QStringLiteral("Senaryo aralığı: ") + formatTl(view.annualLossRangeTl.pessimistic)
                             + QStringLiteral(" – ") + formatTl(view.annualLossRangeTl.optimistic)
                             + (volumeNote.isEmpty() ? QString() : QStringLiteral("\n") + volumeNote));
    QString volumeTip = QStringLiteral("Yıllık kayıp = dönem kaybı × (yıllık iş sayısı ÷ dönemdeki iş sayısı).");
    for (const ModuleVolume& m : view.volumes) {
        volumeTip += QStringLiteral("\n%1: %2 iş/yıl (%3), dönemde %4 iş")
                         .arg(toQString(m.moduleName), formatNumber(m.volume.annualAttempts, 0),
                              toQString(volumeSourceText(m.volume)), QString::number(m.volume.periodAttempts));
        if (m.volume.seasonalityWarning && m.volume.intensityRatio) {
            volumeTip += QStringLiteral(" — dönem tipik olmayabilir (%1 kat)").arg(formatNumber(*m.volume.intensityRatio, 2));
        }
    }
    annualLossNote_->setToolTip(volumeTip);
    annualLossValue_->setToolTip(volumeTip);
    periodLossValue_->setText(formatNumber(view.periodLostHours, 1) + QStringLiteral(" saat"));
    reliabilityValue_->setText(QStringLiteral("Ölçüm ") + formatPercent(view.measuredShare)
                               + QStringLiteral(" · Ağırlık ") + formatPercent(view.weightedToRawRatio));
    unclassifiedValue_->setText(formatTl(view.unclassifiedAnnualizedLossTl));

    // İş birimi 5: Yatırım girilmemişse oran gösterilmez (uydurulmaz).
    if (view.leakage) {
        leakageValue_->setText(formatPercent(view.leakage->expected, 1) + QStringLiteral(" / yıl"));
        leakageNote_->setText((view.leakageIsModuleContribution ? QStringLiteral("Bu modülün katkısı · ")
                                                               : QString())
                              + QStringLiteral("aralık ") + formatPercent(view.leakage->pessimistic, 1)
                              + QStringLiteral(" – ") + formatPercent(view.leakage->optimistic, 1)
                              + QStringLiteral(" · yatırım ") + formatTl(*view.investmentTl));
    } else {
        leakageValue_->setText(QStringLiteral("—"));
        leakageNote_->setText(QStringLiteral("Yatırım tutarı girilmemiş: Varsayımlar bölümünden girin"));
    }

    // --- Öncelik tablosu ------------------------------------------------------
    priorityTable_->setRowCount(static_cast<int>(view.priorities.size()));
    for (int row = 0; row < static_cast<int>(view.priorities.size()); ++row) {
        const DashboardRow& r = view.priorities[static_cast<std::size_t>(row)];
        const ImprovementRecommendation& item = r.item;

        // Tampon 13 (S2): Kayıp ayrıştırılamadıysa öneri bu rakama dayandığı için "(?)" ile işaretlenir.
        QString statusText = item.recommended ? QStringLiteral("ÖNERİLİR") : QStringLiteral("önerilmez");
        if (r.lossUnseparated) {
            statusText += QStringLiteral(" (?)");
        }
        auto* status = textItem(statusText);
        if (r.lossUnseparated) {
            status->setToolTip(unseparatedTooltip());
        }
        priorityTable_->setItem(row, ColRank, numberItem(QString::number(row + 1)));
        priorityTable_->setItem(row, ColStatus, status);
        priorityTable_->setItem(row, ColModule, textItem(toQString(r.moduleName)));
        priorityTable_->setItem(row, ColIssue, textItem(toQString(item.title)));
        priorityTable_->setItem(row, ColRootCause, textItem(rootCauseLabel(item.rootCause)));

        // Kök neden: hücrenin üstüne seçim kutusu (İş birimi 2, karar 4). Altta duran
        // metin öğesi renk/sıralama için kalır; kullanıcı kutuyu görür.
        auto* causeBox = new QComboBox;   // sahibi tablo olur (setCellWidget)
        for (RootCause cause : kAllRootCauses) {
            causeBox->addItem(rootCauseLabel(cause), static_cast<int>(cause));
        }
        causeBox->setCurrentIndex(causeBox->findData(static_cast<int>(item.rootCause)));
        // Bağlantıyı mevcut değer AYARLANDIKTAN SONRA kuruyoruz; aksi halde ilk
        // ayarlamanın kendisi "değişti" sinyali üretip gereksiz kayıt yapardı.
        const std::int64_t issueId = item.issueId;
        connect(causeBox, &QComboBox::currentIndexChanged, this, [this, causeBox, issueId](int) {
            changeRootCause(issueId, static_cast<RootCause>(causeBox->currentData().toInt()));
        });
        priorityTable_->setCellWidget(row, ColRootCause, causeBox);

        auto* action = textItem(toQString(item.action.title));
        action->setToolTip(toQString(item.action.description));   // ayrıntı: fareyle üzerine gelince
        priorityTable_->setItem(row, ColAction, action);
        priorityTable_->setItem(row, ColOwner, textItem(toQString(item.action.owner)));
        priorityTable_->setItem(row, ColAnnualLoss, numberItem(formatTl(item.annualizedWeightedLossTl)));
        priorityTable_->setItem(row, ColRatio, numberItem(formatNumber(item.remediableRatio, 2)));
        priorityTable_->setItem(row, ColSavings, numberItem(formatTl(item.expectedAnnualSavingsTl)));
        priorityTable_->setItem(row, ColCost, numberItem(formatTl(item.solutionCostTl)));
        priorityTable_->setItem(row, ColNetBenefit, numberItem(formatTl(item.score)));

        // İş birimi 3: senaryo aralığı ve sağlamlık
        auto* range = numberItem(formatTl(r.netBenefitTl.pessimistic) + QStringLiteral(" … ")
                                 + formatTl(r.netBenefitTl.optimistic));
        range->setToolTip(QStringLiteral("Kötümser: ") + formatTl(r.netBenefitTl.pessimistic)
                          + QStringLiteral("\nBeklenen: ") + formatTl(r.netBenefitTl.expected)
                          + QStringLiteral("\nİyimser: ") + formatTl(r.netBenefitTl.optimistic)
                          + QStringLiteral("\n(yıllık kayıp ") + formatTl(r.annualLossTl.pessimistic)
                          + QStringLiteral(" – ") + formatTl(r.annualLossTl.optimistic) + ')');
        priorityTable_->setItem(row, ColRange, range);
        auto* robustness = textItem(toQString(robustnessLabel(r.robustness)));
        priorityTable_->setItem(row, ColRobustness, robustness);

        // İş birimi 4: geri ödeme (beklenen) + senaryo aralığı ipucu
        auto* payback = numberItem(formatPayback(item.payback));
        payback->setToolTip(QStringLiteral("Kötümser: ") + formatPayback(r.payback.pessimistic)
                            + QStringLiteral("\nBeklenen: ") + formatPayback(r.payback.expected)
                            + QStringLiteral("\nİyimser: ") + formatPayback(r.payback.optimistic));
        priorityTable_->setItem(row, ColPayback, payback);

        // Uyarı metni Qt'siz tek yerden (rowWarningText): CSV ile aynı.
        auto* warning = textItem(toQString(rowWarningText(r)));
        QStringList warningTips;
        if (item.solutionCostMissing) {
            warningTips << QStringLiteral("Çözüm maliyeti 0: 'ücretsiz' mi yoksa 'henüz girilmedi' mi "
                                          "ayırt edilemez. Bu satır yapay olarak üst sıralara çıkabilir.");
        }
        if (r.lossUnseparated) {
            warningTips << unseparatedTooltip();
        }
        if (r.comparativeAdjustmentAnnualTl > 0.0) {
            warningTips << adjustedTooltip();
        }
        warning->setToolTip(warningTips.join(QStringLiteral("\n\n")));
        priorityTable_->setItem(row, ColWarning, warning);

        // Görsel ayrım: öneriler yeşil-kalın, önerilmeyenler gri.
        QFont font = status->font();
        font.setBold(item.recommended);
        status->setFont(font);
        const QColor color = item.recommended ? QColor("#1e7b34") : QColor("#999999");
        for (int col = 0; col < PriorityColumnCount; ++col) {
            if (col == ColStatus || !item.recommended) {
                priorityTable_->item(row, col)->setForeground(color);
            }
        }
        robustness->setForeground(robustnessColor(r.robustness));
        QFont robustnessFont = robustness->font();
        robustnessFont.setBold(r.robustness == Robustness::Robust);
        robustness->setFont(robustnessFont);
    }
    // Tüm sütunlar içeriğine göre (sorun adı kesilmesin); kalan boşluğu son sütun alsın.
    updateSortIndicator();   // Tampon 10: hangi sütuna göre sıralı olduğu görünsün (genişlikten önce)
    priorityTable_->resizeColumnsToContents();
    priorityTable_->horizontalHeader()->setStretchLastSection(true);

    // --- Sekmeler (Tampon 16a): hepsi aynı veriyi alır; hangisinin ne çizdiğini MainWindow bilmez.
    for (IDashboardView* part : views_) {
        part->showData(view);
    }

    // CSV dışa aktarma "ekranda ne varsa o"yu yazsın diye son hesap saklanır (karar 2).
    lastView_ = view;
    lastAssumptions_ = *assumptions;

    statusBar()->showMessage(QStringLiteral("Hesaplandı: saatlik ") + formatTl(assumptions->hourlyCost())
                             + QStringLiteral(", yavaşlık eşiği ") + formatNumber(assumptions->slownessThreshold(), 2)
                             + QStringLiteral(". Rakamlar saklanmaz; her seferinde güncel veri ve varsayımlarla hesaplanır."));
}

void MainWindow::saveAssumptions()
{
    // Domain kuralları (Assumptions setter'ları) burada da geçerli: Geçersiz bir
    // değer DomainError fırlatır ve kullanıcıya gösterilir; hiçbir şey kaydedilmez.
    // Yatırım tutarı önce okunur: Metin sayı değilse hiçbir şey kaydedilmeden durulur.
    bool investmentOk = false;
    const std::optional<double> investment = parseAmount(investment_->text(), investmentOk);
    if (!investmentOk) {
        showError(QStringLiteral("Yatırım tutarı geçersiz"),
                  QStringLiteral("Bir tutar girin (örn. 2.500.000) ya da \"bilinmiyor\" için boş bırakın."));
        return;
    }
    // Tampon 14b: Yıllık işlem sayısı (yalnızca tek modül seçiliyken). Boş = bilinmiyor.
    bool volumeOk = true;
    const std::optional<std::int64_t> volumeModule = annualVolume_->isEnabled() ? selectedModuleId() : std::nullopt;
    const std::optional<double> volume =
        volumeModule ? parseAmount(annualVolume_->text(), volumeOk) : std::nullopt;
    if (!volumeOk) {
        showError(QStringLiteral("Yıllık işlem sayısı geçersiz"),
                  QStringLiteral("Bir sayı girin (örn. 2.730) ya da \"veriden tahmin\" için boş bırakın."));
        return;
    }
    const std::optional<double> previousVolume = storedAnnualVolume();
    // Tampon 10 (karar 1): "önce → sonra" mesajı için kayıttan ÖNCEKİ durum.
    const std::optional<Assumptions> previous = assumptions_.findByOrganization(identity_.organizationId);
    const std::optional<Application> previousApplication = structure_.findApplication(identity_.applicationId);
    const std::optional<double> previousInvestment =
        previousApplication ? previousApplication->investmentCost() : std::nullopt;
    const std::optional<double> previousLoss =
        lastView_ ? std::optional<double>(lastView_->annualizedWeightedLossTl) : std::nullopt;
    std::vector<std::string> changes;
    try {
        Assumptions updated = assumptions_.findByOrganization(identity_.organizationId)
                                  .value_or(Assumptions(hourlyCost_->value()));
        updated.setHourlyCost(hourlyCost_->value());
        updated.setSlownessThreshold(slownessThreshold_->value());
        updated.setConfidenceDelta(confidenceDelta_->value());
        for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
            updated.setConfidenceWeight(kAllDataSources[i], weights_[i]->value());
        }
        if (previous) {
            changes = describeAssumptionChanges(*previous, updated, previousInvestment, investment);
        }
        if (volumeModule) {
            // Tampon 14b. İLK kaydedilen bu: Domain kuralı (> 0) burada denetlenir; 0 girilirse
            // DomainError fırlar ve varsayımlar da kaydedilmez (varsayım değerleri yukarıdaki
            // setter'larda zaten denetlendi).
            updateModuleAnnualVolume(structure_, *volumeModule, volume);
            if (const auto text = describeAnnualVolumeChange(moduleFilter_->currentText().toStdString(),
                                                             previousVolume, volume)) {
                changes.push_back(*text);
            }
        }
        assumptions_.save(identity_.organizationId, updated);
        updateInvestmentCost(structure_, identity_.applicationId, investment);   // İş birimi 5
    } catch (const std::exception& e) {
        showError(QStringLiteral("Varsayımlar kaydedilemedi"), QString::fromUtf8(e.what()));
        return;
    }
    refresh();
    updateUnsavedState();   // kaydedildi: uyarı kalkar

    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    if (previous && changes.empty()) {
        statusBar()->showMessage(QStringLiteral("Değişiklik yok (%1): varsayımlar zaten bu değerlerde.").arg(time));
        return;
    }
    QString message = QStringLiteral("Kaydedildi (%1): ").arg(time);
    for (std::size_t i = 0; i < changes.size(); ++i) {
        message += (i > 0 ? QStringLiteral("; ") : QString()) + toQString(changes[i]);
    }
    if (previousLoss && lastView_) {
        message += QStringLiteral(". Yıllık kayıp %1 → %2.")
                       .arg(formatTl(*previousLoss), formatTl(lastView_->annualizedWeightedLossTl));
    }
    statusBar()->showMessage(message);
}

void MainWindow::regenerateDemo()
{
    const auto answer = QMessageBox::question(
        this, QStringLiteral("Demo verisi"),
        QStringLiteral("Tüm veriler silinip demo verisi yeniden oluşturulacak "
                       "(varsayımlardaki değişiklikler de sıfırlanır). Devam edilsin mi?"));
    if (answer != QMessageBox::Yes) {
        return;
    }
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        identity_ = regenerate_();
        QApplication::restoreOverrideCursor();
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        showError(QStringLiteral("Demo verisi oluşturulamadı"), QString::fromUtf8(e.what()));
        return;
    }
    reloadModules();
    loadAssumptionsForm();
    refresh();
}

void MainWindow::changeRootCause(std::int64_t issueId, RootCause cause)
{
    // Tampon 10 (karar 4): Mesaj için değişiklikten ÖNCEKİ ad ve kök neden.
    const std::optional<Issue> before = issues_.findById(issueId);
    bool changed = false;
    try {
        reclassifyIssue(issues_, issueId, cause);   // iş işlemi application katmanında
        changed = before.has_value() && before->rootCause() != cause;
    } catch (const std::exception& e) {
        showError(QStringLiteral("Kök neden kaydedilemedi"), QString::fromUtf8(e.what()));
    }
    QString message;
    if (changed) {
        message = QStringLiteral("%1: %2 → %3. Önerilen aksiyon artık \"%4\"; öncelik değişmedi "
                                 "(kök neden aksiyonu belirler, sırayı değil).")
                      .arg(toQString(before->title()), rootCauseLabel(before->rootCause()), rootCauseLabel(cause),
                           toQString(recommendActionFor(cause).title));
    }
    // DİKKAT: refresh() burada DOĞRUDAN çağrılmaz. Bu fonksiyon, tablodaki seçim
    // kutusunun "değişti" sinyalinin içinden çalışıyor; refresh() tabloyu yeniden
    // kurarken o kutuyu SİLER. Sinyali işlenmekte olan bir nesneyi silmek
    // tanımsız davranıştır (çökme). QueuedConnection: "Bu işi olay kuyruğuna koy,
    // mevcut sinyal tamamen bittikten sonra çalıştır."
    QMetaObject::invokeMethod(
        this,
        [this, message] {
            refresh();
            if (!message.isEmpty()) {
                statusBar()->showMessage(message);   // refresh'ten SONRA: ezilmesin
            }
        },
        Qt::QueuedConnection);
}

void MainWindow::exportPriorityCsv()
{
    if (!lastView_.has_value() || !lastAssumptions_.has_value()) {
        showError(QStringLiteral("Dışa aktarılacak veri yok"),
                  QStringLiteral("Önce rakamların hesaplanması gerekiyor (varsayımlar eksik olabilir)."));
        return;
    }

    // Önerilen yer: Belgeler klasörü + "apppulse_oncelik_<başlangıç>_<son gün>.csv".
    const QString suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/')
                            + toQString(suggestedCsvFileName(periodStart_, periodEnd_));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Öncelik listesini CSV olarak dışa aktar"),
                                                      suggested, QStringLiteral("CSV dosyası (*.csv)"));
    if (path.isEmpty()) {
        // Kullanıcı vazgeçti. Yine de geri bildirim ver: "hiçbir şey olmadı" belirsizliği kalmasın.
        statusBar()->showMessage(QStringLiteral("Dışa aktarma iptal edildi."), 5000);
        return;
    }

    CsvReportContext context;
    context.organizationName = identity_.organizationName.toStdString();   // Qt 6: toStdString UTF-8 verir
    context.applicationName = identity_.applicationName.toStdString();
    context.sourceName = identity_.sourceName.toStdString();
    context.simulated = identity_.simulated;
    context.periodStart = periodStart_;
    context.periodEnd = periodEnd_;
    context.moduleFilter = moduleFilter_->currentText().toStdString();
    context.sortOrder = sortOrder_->currentText().toStdString();
    context.assumptions = *lastAssumptions_;
    const std::string csv = buildPriorityCsv(*lastView_, context);

    // QSaveFile: önce geçici dosyaya yazar, commit() ile yerine koyar. Yazma yarıda kalırsa
    // (disk dolu vb.) var olan dosya bozulmaz. Alternatif QFile doğrudan üzerine yazardı.
    QSaveFile file(path);
    const bool written = file.open(QIODevice::WriteOnly)
                      && file.write(csv.data(), static_cast<qint64>(csv.size())) == static_cast<qint64>(csv.size())
                      && file.commit();
    if (!written) {
        showError(QStringLiteral("Dosya yazılamadı"),
                  file.errorString()
                      + QStringLiteral("\n\nDosya Excel'de açıksa kapatıp yeniden deneyin."));
        return;
    }
    statusBar()->showMessage(QStringLiteral("Dışa aktarıldı: %1 (%2 sorun)")
                                 .arg(QDir::toNativeSeparators(path))
                                 .arg(lastView_->priorities.size()));
}

void MainWindow::openEmployeeScreen()
{
    const std::optional<Assumptions> assumptions = assumptions_.findByOrganization(identity_.organizationId);
    if (!assumptions.has_value()) {
        showError(QStringLiteral("Varsayımlar eksik"), QStringLiteral("Önce varsayımları girip kaydedin."));
        return;
    }
    // Tüm modüller: Çalışan, yöneticinin panelde seçtiği filtreden bağımsız olarak kendi sorularını görür.
    std::vector<std::int64_t> allModules;
    for (const Module& module : dashboard_.modules(identity_.applicationId)) {
        allModules.push_back(*module.id());
    }
    EmployeeEscapeDialog dialog(escapes_, allModules, *assumptions, this);
    dialog.exec();   // modal: kapanana kadar burada beklenir
    if (dialog.answeredCount() > 0) {
        refresh();   // yeni güvenle yeniden hesapla
        statusBar()->showMessage(QStringLiteral("Çalışan ekranında %1 cevap verildi; rakamlar güncellendi.")
                                     .arg(dialog.answeredCount()));
    }
}

void MainWindow::showError(const QString& title, const QString& message)
{
    QMessageBox::warning(this, title, message);
}

} // namespace apppulse::ui
