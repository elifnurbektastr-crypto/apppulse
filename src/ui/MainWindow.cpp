#include "ui/MainWindow.h"

#include "ui/Translate.h"

#include "application/AssumptionChanges.h"
#include "application/CsvReport.h"
#include "application/DisplayNames.h"
#include "application/RootCauseAdvisor.h"
#include "application/AnnualVolume.h"
#include "application/InvestmentLeakage.h"
#include "application/IssueClassification.h"
#include "ui/AssumptionsPanel.h"
#include "ui/BudgetPage.h"
#include "ui/EmployeeEscapeDialog.h"
#include "ui/EscapeTab.h"
#include "ui/ImpactTab.h"
#include "ui/IssuesTab.h"
#include "ui/NetBenefitTab.h"
#include "ui/PlacesTab.h"
#include "ui/PriorityTable.h"
#include "ui/RootCauseTab.h"
#include "ui/ManagerReport.h"
#include "ui/OverviewPage.h"
#include "ui/Theme.h"
#include "ui/AppSettings.h"
#include "ui/SettingsPage.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QAction>
#include <QProcess>
#include <QLocale>
#include <QDate>
#include <QButtonGroup>
#include <QStackedWidget>
#include <QToolButton>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QDateTime>
#include <QTime>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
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

MainWindow::MainWindow(const DashboardService& dashboard, IAssumptionsRepository& assumptions,
                       IIssueRepository& issues, IStructureRepository& structure, EscapeCheckService& escapes,
                       DataIdentity identity, DataSourceActions actions, const AppSettings& settings,
                       QWidget* parent)
    : QMainWindow(parent)
    , dashboard_(dashboard)
    , assumptions_(assumptions)
    , issues_(issues)
    , structure_(structure)
    , escapes_(escapes)
    , identity_(std::move(identity))
    , actions_(std::move(actions))
    , hiddenCards_(settings.hiddenCards)
{
    settingsPage_ = new SettingsPage(settings);
    setWindowTitle(T("AppPulse — Yazılım yatırımı karar destek paneli"));
    resize(1280, 800);
    buildUi();
    buildMenu();
    reloadModules();
    reloadSources();   // Tampon 21c
    reloadPeriods();
    assumptionsPanel_->loadFromStore();
    refresh();
}

namespace {

// Bir parçayı beyaz karta koyar (başlıksız: başlık zaten üst çubukta sayfa adı olarak var).
// Tampon 21b: Kart içeriği kadar yer kaplar; sayfanın kalanı boş kalır (eskiden kart bütün sayfayı dolduruyordu).
QWidget* inCard(QWidget* content)
{
    auto* page = new QWidget;
    auto* pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    auto* frame = new QFrame;
    frame->setObjectName(QStringLiteral("card"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->addWidget(content);
    pageLayout->addWidget(frame);
    pageLayout->addStretch(1);
    return page;
}

} // namespace

void MainWindow::buildUi()
{
    // Tampon 19a: Sol menü + üst çubuk + sayfalar. Eskiden her şey tek ekrandaydı (kartlar, liste, sekmeler,
    // varsayımlar); yönetici için fazla yazı ve kalabalıktı. Şimdi ilk ekran "Genel bakış" (rakam ve grafik),
    // ayrıntılar menüdeki sayfalarda.
    setStyleSheet(theme::styleSheet());
    resize(1440, 900);
    auto* central = new QWidget;
    auto* outer = new QHBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // --- Sol menü --------------------------------------------------------------
    auto* nav = new QFrame;
    nav->setObjectName(QStringLiteral("nav"));
    nav->setFixedWidth(76);
    auto* navLayout = new QVBoxLayout(nav);
    navLayout->setContentsMargins(14, 18, 14, 18);
    navLayout->setSpacing(10);
    auto* logo = new QLabel(QStringLiteral("AP"));
    logo->setObjectName(QStringLiteral("logo"));
    logo->setFixedSize(48, 48);
    logo->setAlignment(Qt::AlignCenter);
    logo->setToolTip(QStringLiteral("AppPulse"));
    navLayout->addWidget(logo);
    navLayout->addSpacing(20);
    outer->addWidget(nav);

    // --- Sağ taraf: üst çubuk + sayfalar ----------------------------------------
    auto* main = new QWidget;
    main->setObjectName(QStringLiteral("page"));
    auto* mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(28, 20, 28, 16);
    mainLayout->setSpacing(16);
    auto* top = new QHBoxLayout;
    top->setSpacing(12);
    auto* titles = new QVBoxLayout;
    titles->setSpacing(2);
    pageTitle_ = new QLabel;
    pageTitle_->setObjectName(QStringLiteral("pageTitle"));
    pageSubtitle_ = new QLabel;
    pageSubtitle_->setObjectName(QStringLiteral("pageSubtitle"));
    titles->addWidget(pageTitle_);
    titles->addWidget(pageSubtitle_);
    top->addLayout(titles);
    top->addStretch();
    simulatedChip_ = createChip(T("SİMÜLE VERİ"), theme::kAmber, theme::kWarnSoft);
    simulatedChip_->setToolTip(T("Bu rakamlar simülasyon verisinden; gerçek ölçüm değil (Bölüm 10)."));
    top->addWidget(simulatedChip_);
    sourceBox_ = new QComboBox;
    sourceBox_->setMinimumWidth(240);
    sourceBox_->setToolTip(T("Veri kaynağı: demo ve içe aktarılan veriler (CSV, ajan)"));
    top->addWidget(sourceBox_);
    periodBox_ = new QComboBox;
    periodBox_->setMinimumWidth(170);
    periodBox_->setToolTip(T("Analiz dönemi (ay). Beklenen süre ve yıllık hacim tüm geçmişten hesaplanır."));
    top->addWidget(periodBox_);
    moduleFilter_ = new QComboBox;
    moduleFilter_->setMinimumWidth(200);
    moduleFilter_->setToolTip(T("Modül: bütün sayfalar bu seçime göre"));
    top->addWidget(moduleFilter_);
    mainLayout->addLayout(top);
    pages_ = new QStackedWidget;
    mainLayout->addWidget(pages_, 1);
    outer->addWidget(main, 1);

    // --- Sayfalar (Tampon 16a: her parça kendi sınıfı, IDashboardView) ------------
    overview_ = new OverviewPage;
    overview_->setExplainAnnualLoss([this] { explainAnnualLoss(); });
    overview_->setHiddenCards(hiddenCards_);   // Tampon 21e
    auto* placesTab = new PlacesTab;   // Tampon 18d: "Nerede kaybediliyor?" (modül × ekran)

    // Kararlar: öncelik listesi + sıralama ölçütü (İş birimi 4: "Önerilir" etiketi ölçütten bağımsız).
    auto* decisions = new QWidget;
    auto* decisionsLayout = new QVBoxLayout(decisions);
    decisionsLayout->setContentsMargins(0, 0, 0, 0);
    auto* sortRow = new QHBoxLayout;
    if (actions_.markFixApplied) {
        auto* applied = new QPushButton(T("✓ Uygulandı olarak işaretle…"));
        applied->setToolTip(T("Bir düzeltme yapıldıysa kaydedin: sorun çözülür ve Önce / sonra sayfasında "
                                           "tahmini tasarruf ile gerçekleşen karşılaştırılır."));
        connect(applied, &QPushButton::clicked, this, [this] { recordFix(); });
        sortRow->addWidget(applied);
    }
    sortRow->addStretch();
    sortRow->addWidget(new QLabel(T("Sırala:")));
    sortOrder_ = new QComboBox;
    sortOrder_->addItem(T("Net fayda (ilk yıl)"), static_cast<int>(PriorityOrder::NetBenefit));
    sortOrder_->addItem(T("Geri ödeme süresi (kısa önce)"), static_cast<int>(PriorityOrder::Payback));
    sortRow->addWidget(sortOrder_);
    decisionsLayout->addLayout(sortRow);
    // Öncelik listesi kök neden değişikliğini sinyalle bildirir; kaydı ve yeniden hesabı MainWindow yapar.
    auto* priorityTable = new PriorityTable;
    connect(priorityTable, &PriorityTable::rootCauseChanged, this,
            [this](std::int64_t issueId, RootCause cause) { changeRootCause(issueId, cause); });
    connect(priorityTable, &PriorityTable::economicsChanged, this,
            [this](std::int64_t issueId, std::optional<double> cost, std::optional<double> ratio) {
                changeEconomics(issueId, cost, ratio);
            });
    connect(priorityTable, &PriorityTable::editRejected, this, [this](const QString& message) {
        showError(T("Değer kaydedilmedi"), message);
        QMetaObject::invokeMethod(this, [this] { refresh(false); }, Qt::QueuedConnection);   // eski değer geri gelir
    });
    decisionsLayout->addWidget(inCard(priorityTable), 1);   // inCard altta boşluk bırakır

    // Analiz: sorunlar, net fayda, kök neden (grafikler) tek sayfada sekmelerle.
    auto* issuesTab = new IssuesTab;
    auto* netBenefitTab = new NetBenefitTab;
    auto* rootCauseTab = new RootCauseTab;
    auto* analysis = new QTabWidget;
    analysis->addTab(issuesTab, T("Sorunlar"));
    analysis->addTab(netBenefitTab, T("Net fayda"));
    analysis->addTab(rootCauseTab, T("Kök neden"));

    auto* impactTab = new ImpactTab;
    auto* budgetPage = new BudgetPage;   // Tampon 20b: bütçe kısıtlı düzeltme seçimi
    auto* escapeTab = new EscapeTab(escapes_);

    // Varsayımlar: kaydedince sinyal gelir; yeniden hesap ve "önce → sonra" mesajı burada (Tampon 16c).
    assumptionsPanel_ = new AssumptionsPanel(assumptions_, structure_);
    assumptionsPanel_->setContext(identity_.organizationId, identity_.applicationId);
    connect(assumptionsPanel_, &AssumptionsPanel::saved, this,
            [this](const QStringList& changes, bool hadPrevious) { showSaveResult(changes, hadPrevious); });
    auto* assumptionsPage = new QWidget;
    auto* assumptionsLayout = new QHBoxLayout(assumptionsPage);
    assumptionsLayout->setContentsMargins(0, 0, 0, 0);
    assumptionsLayout->addWidget(inCard(assumptionsPanel_), 1);
    assumptionsLayout->addStretch(1);

    views_ = {overview_, budgetPage, priorityTable, placesTab, issuesTab, netBenefitTab, rootCauseTab, impactTab, escapeTab};

    // Menü düğmeleri: simge (Segoe MDL2 Assets) + ipucunda sayfa adı.
    auto* group = new QButtonGroup(this);
    group->setExclusive(true);
    const auto addPage = [&](const QString& glyph, const QString& title, QWidget* page) {
        const int index = pages_->addWidget(page);
        pageTitles_ << title;
        auto* button = new QToolButton;
        button->setObjectName(QStringLiteral("navButton"));
        button->setText(glyph);
        button->setToolTip(title);
        button->setCheckable(true);
        button->setFixedSize(48, 48);
        button->setCursor(Qt::PointingHandCursor);
        group->addButton(button, index);
        navButtons_.push_back(button);
        connect(button, &QToolButton::clicked, this, [this, index] { showPage(index); });
        return button;
    };
    navLayout->addWidget(addPage(QStringLiteral(u"\uE80F"), T("Genel bakış"), overview_));
    navLayout->addWidget(addPage(QStringLiteral(u"\uE707"), T("Nerede kaybediliyor?"), inCard(placesTab)));
    navLayout->addWidget(addPage(QStringLiteral(u"\uE8FD"), T("Kararlar"), decisions));
    navLayout->addWidget(addPage(QStringLiteral(u"\uE8EF"), T("Bütçe planı"), budgetPage));
    navLayout->addWidget(addPage(QStringLiteral(u"\uE9D2"), T("Analiz"), inCard(analysis)));
    impactPageIndex_ = pages_->count();
    navLayout->addWidget(addPage(QStringLiteral(u"\uE81C"), T("Önce / sonra"), inCard(impactTab)));
    const int escapeIndex = pages_->count();
    navLayout->addWidget(addPage(QStringLiteral(u"\uE8AB"), T("Kaçış teyitleri"), inCard(escapeTab)));
    navLayout->addStretch();
    navLayout->addWidget(addPage(QStringLiteral(u"\uE771"), T("Ayarlar"), settingsPage_));
    settingsPage_->setOnRestart([] {
        // Tampon 21e: Ayar kaydedildi -> kendini yeniden aç (argümansız: açılışta tekrar içe aktarma yapılmasın).
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
        QCoreApplication::quit();
    });
    navLayout->addWidget(addPage(QStringLiteral(u"\uE713"), T("Varsayımlar"), assumptionsPage));

    // Kaçış sayfası yalnızca bekleyen SAYIYI bildirir (karar 3); adı ve menü ipucu burada güncellenir.
    connect(escapeTab, &EscapeTab::pendingCountChanged, this, [this, escapeIndex](int pending) {
        const QString title = pending == 0 ? T("Kaçış teyitleri")
                                           : T("Kaçış teyitleri (%1 bekliyor)").arg(pending);
        pageTitles_[escapeIndex] = title;
        navButtons_[static_cast<std::size_t>(escapeIndex)]->setToolTip(title);
        if (pages_->currentIndex() == escapeIndex) {
            pageTitle_->setText(title);
        }
    });

    setCentralWidget(central);   // pencere, central'ın (ve tüm çocuklarının) sahibi olur
    showPage(0);

    // --- Sinyal/slot bağlantıları -------------------------------------------
    // Tampon 10 (karar 4): Her eylemin kendi mesajı. Mesaj refresh'ten SONRA yazılır: refresh
    // durum çubuğuna "Hesaplandı …" yazar; eylem mesajı onun üzerine gelir, ezilmez.
    connect(moduleFilter_, &QComboBox::currentIndexChanged, this, [this](int) {
        // Tampon 14b: Yıllık işlem sayısı alanı seçili modüle ait.
        assumptionsPanel_->setSelectedModule(selectedModuleId(), moduleFilter_->currentText().toStdString());
        refresh();
        const std::size_t count = lastView_ ? lastView_->priorities.size() : 0;
        statusBar()->showMessage(T("Filtre: %1 (%2 sorun). Göstergeler ve sızıntı bu seçime göre.")
                                     .arg(moduleFilter_->currentText())
                                     .arg(count));
    });
    connect(sourceBox_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= sources_.size()) {
            return;
        }
        const DataSourceEntry entry = sources_[static_cast<std::size_t>(index)];   // kopya: liste yeniden kurulur
        if (entry.identity.organizationId == identity_.organizationId) {
            return;
        }
        applyIdentity(entry.identity);
        statusBar()->showMessage(T("Veri kaynağı: %1 (%2 deneme).").arg(entry.label).arg(entry.attemptCount));
    });
    connect(periodBox_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= periodOptions_.size()) {
            return;
        }
        const AnalysisPeriod period = periodOptions_[static_cast<std::size_t>(index)];
        identity_.periodStart = period.start;
        identity_.periodEnd = period.end;
        identity_.fullMonthPeriod = period.fullMonth;
        refresh();
        statusBar()->showMessage(T("Dönem: %1%2").arg(periodBox_->currentText(),
            period.fullMonth ? QString() : T(" (ayın tamamında veri yok: rakamlar kısmi aya göre)")));
    });
    connect(sortOrder_, &QComboBox::currentIndexChanged, this, [this](int) {
        refresh(false);   // sıralama kaybı değiştirmez: eğilim yeniden hesaplanmaz
        const auto order = static_cast<PriorityOrder>(sortOrder_->currentData().toInt());
        statusBar()->showMessage(order == PriorityOrder::Payback
            ? T("Sıralandı: geri ödeme süresine göre (en hızlı geri ödenen üstte). "
                             "\"ÖNERİLİR\" etiketleri değişmez.")
            : T("Sıralandı: ilk yıl net faydaya göre (en yüksek üstte). "
                             "\"ÖNERİLİR\" etiketleri değişmez."));
    });
}

void MainWindow::saveScreenshots(const QString& folder)
{
    QDir().mkpath(folder);
    for (int i = 0; i < pages_->count(); ++i) {
        showPage(i);
        QCoreApplication::processEvents();
        grab().save(QDir(folder).filePath(QStringLiteral("sayfa_%1.png").arg(i + 1)));
    }
    if (std::unique_ptr<QDialog> dialog = createExplainDialog()) {   // Tampon 20a: döküm penceresi
        dialog->setAttribute(Qt::WA_DontShowOnScreen);
        dialog->show();
        QCoreApplication::processEvents();
        dialog->grab().save(QDir(folder).filePath(QStringLiteral("hesap_dokumu.png")));
    }
    if (lastView_ && lastAssumptions_) {   // Tampon 21f: raporun kendisi de (kontrol için)
        writeManagerReportPdf(QDir(folder).filePath(QStringLiteral("rapor.pdf")),
                              managerReportHtml(*lastView_, identity_, *lastAssumptions_), nullptr);
    }
    showPage(0);
}

void MainWindow::explainAnnualLoss()
{
    std::unique_ptr<QDialog> dialog = createExplainDialog();
    if (dialog) {
        dialog->exec();
    }
}

std::unique_ptr<QDialog> MainWindow::createExplainDialog()
{
    if (!lastView_ || !lastAssumptions_) {
        return nullptr;
    }
    const DashboardData& d = *lastView_;
    const LossBreakdown b = application::explainAnnualLoss(d, *lastAssumptions_);

    auto dialog = std::make_unique<QDialog>(this);
    dialog->setWindowTitle(T("Yıllık kayıp nasıl hesaplandı?"));
    dialog->setStyleSheet(QStringLiteral("QDialog { background: %1; }").arg(theme::kCard.name()));
    auto* layout = new QVBoxLayout(dialog.get());
    layout->setContentsMargins(24, 20, 24, 20);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(10);
    int row = 0;
    // Her satır: işlem işareti, ad, değer, kısa açıklama (gri).
    const auto addRow = [&](const QString& op, const QString& name, const QString& value, const QString& note,
                            bool result = false) {
        auto* opLabel = new QLabel(op);
        opLabel->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 16px;").arg(theme::kAccent.name()));
        auto* nameLabel = new QLabel(name);
        auto* valueLabel = new QLabel(value);
        valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valueLabel->setStyleSheet(result ? QStringLiteral("font-weight: 700; font-size: 18px;")
                                         : QStringLiteral("font-weight: 600;"));
        auto* noteLabel = new QLabel(note);
        noteLabel->setStyleSheet(mutedStyle());
        grid->addWidget(opLabel, row, 0);
        grid->addWidget(nameLabel, row, 1);
        grid->addWidget(valueLabel, row, 2);
        grid->addWidget(noteLabel, row, 3);
        ++row;
    };
    addRow(QString(), T("Dönem kaybı"),
           formatNumber(b.lostMinutes / 60.0, 1) + T(" saat"),
           T("%1 – %2, ölçülen + tahmini (%3 dk)")
               .arg(formatDate(identity_.periodStart), formatDate(identity_.periodEnd.plusMinutes(-1)),
                    formatNumber(b.lostMinutes, 0)));
    addRow(QStringLiteral("×"), T("Saatlik iş gücü maliyeti"), formatTl(b.hourlyCostTl),
           T("Varsayımlar sayfasından"));
    addRow(QStringLiteral("="), T("Ağırlıksız kayıp (dönem)"), formatTl(b.rawTl), QString());
    addRow(QStringLiteral("×"), T("Güven ağırlığı"), formatPercent(b.weightRatio),
           T("Ölçüm %1, çalışan bildirimi %2 …: tahmine dayanan kısım daha az sayılır")
               .arg(formatNumber(lastAssumptions_->confidenceWeight(DataSource::Otomatik), 2),
                    formatNumber(lastAssumptions_->confidenceWeight(DataSource::CalisanBildirimi), 2)));
    addRow(QStringLiteral("="), T("Ağırlıklı kayıp (dönem)"), formatTl(b.weightedTl), QString());
    QString volumes;
    for (const ModuleVolume& m : d.volumes) {
        volumes += (volumes.isEmpty() ? QString() : QStringLiteral(", ")) + toQString(m.moduleName)
                 + QStringLiteral(" ×") + formatNumber(m.volume.periodAttempts > 0
                                                           ? m.volume.annualAttempts / m.volume.periodAttempts
                                                           : 0.0, 1);
    }
    addRow(QStringLiteral("×"), T("Yıllık hacim çarpanı"),
           b.annualFactor ? QStringLiteral("×") + formatNumber(*b.annualFactor, 2) : QStringLiteral("—"),
           T("yıllık iş ÷ dönemdeki iş (modül başına: %1)").arg(volumes));
    addRow(QStringLiteral("="), T("Yıllık kayıp"), formatTl(b.annualTl), QString(), true);
    layout->addLayout(grid);

    double causes = 0.0;
    for (const RootCauseLoss& c : d.lossByRootCause) {
        causes += c.annualizedWeightedLossTl;
    }
    auto* parts = new QLabel(T("Parçaları: kök nedenler %1 + belirsiz %2 + çözülmüş sorunlar %3 = %4.\n"
                                            "Yuvarlama: ekrandaki TL'ler tam sayıya yuvarlanır; hesap yuvarlanmadan "
                                            "yapılır, bu yüzden son basamakta 1 TL fark görülebilir.")
                                 .arg(formatTl(causes), formatTl(d.unclassifiedAnnualizedLossTl),
                                      formatTl(d.resolvedAnnualizedLossTl), formatTl(d.annualizedWeightedLossTl)));
    parts->setStyleSheet(mutedStyle());
    parts->setWordWrap(true);
    layout->addSpacing(8);
    layout->addWidget(parts);
    auto* close = new QPushButton(T("Tamam"));
    connect(close, &QPushButton::clicked, dialog.get(), &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    return dialog;
}

void MainWindow::recordFix()
{
    if (!lastView_ || lastView_->priorities.empty()) {
        showError(T("Açık sorun yok"), T("Bu seçimde düzeltmesi kaydedilecek açık sorun yok."));
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(T("Düzeltme uygulandı"));
    dialog.setStyleSheet(QStringLiteral("QDialog { background: %1; }").arg(theme::kCard.name()));
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    auto* form = new QFormLayout;
    auto* issueBox = new QComboBox;
    for (const DashboardRow& row : lastView_->priorities) {
        issueBox->addItem(toQString(row.moduleName) + QStringLiteral(" · ") + toQString(row.item.title),
                          QVariant::fromValue<qlonglong>(row.item.issueId));
    }
    auto* dateEdit = new QDateEdit(QDate::currentDate());
    dateEdit->setCalendarPopup(true);
    dateEdit->setMaximumDate(QDate::currentDate());   // gelecekte uygulanmış düzeltme olmaz
    dateEdit->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    auto* noteEdit = new QLineEdit;
    noteEdit->setPlaceholderText(T("ör. ekran sadeleştirildi (isteğe bağlı)"));
    form->addRow(T("Sorun:"), issueBox);
    form->addRow(T("Uygulama tarihi:"), dateEdit);
    form->addRow(T("Not:"), noteEdit);
    layout->addLayout(form);
    auto* info = new QLabel(T("Sorun \"çözüldü\" olur ve öncelik listesinden çıkar. Önce / sonra sayfası bu "
                                           "tarihten önceki ve sonraki kaybı karşılaştırır. Kayıt sonradan değiştirilemez."));
    info->setWordWrap(true);
    info->setStyleSheet(mutedStyle());
    layout->addWidget(info);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(T("Kaydet"));
    buttons->button(QDialogButtonBox::Cancel)->setText(T("Vazgeç"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) {
        statusBar()->showMessage(T("Düzeltme kaydı iptal edildi."), 5000);
        return;
    }
    const QDate date = dateEdit->date();
    const QString title = issueBox->currentText();
    try {
        actions_.markFixApplied(issueBox->currentData().toLongLong(), DateTime(date.year(), date.month(), date.day()),
                                noteEdit->text());
    } catch (const std::exception& e) {
        showError(T("Kaydedilemedi"), QString::fromUtf8(e.what()));
        return;
    }
    refresh();
    showPage(impactPageIndex_);
    statusBar()->showMessage(T("Kaydedildi: %1 uygulandı (%2). Önce / sonra karşılaştırması aşağıda; "
                                            "sonrası için yeterli veri biriktikçe netleşir.")
                                 .arg(title, date.toString(QStringLiteral("dd.MM.yyyy"))));
}

void MainWindow::showPage(int index)
{
    pages_->setCurrentIndex(index);
    pageTitle_->setText(pageTitles_[index]);
    navButtons_[static_cast<std::size_t>(index)]->setChecked(true);
}

void MainWindow::buildMenu()
{
    QMenu* fileMenu = menuBar()->addMenu(T("&Dosya"));
    // Tampon 17c: Kendi verini yükle (docs/ICE_AKTARMA.md). Demo verisine dokunulmaz.
    if (actions_.importFolder) {
        QAction* importAction = fileMenu->addAction(T("CSV'den veri &yükle…"));
        importAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+O")));
        connect(importAction, &QAction::triggered, this, [this] { importFolder(ImportKind::Csv); });
    }
    if (actions_.importAgentFolder) {
        QAction* agentAction = fileMenu->addAction(T("&Ajan günlüklerini yükle…"));
        agentAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
        connect(agentAction, &QAction::triggered, this, [this] { importFolder(ImportKind::Agent); });
    }
    if (actions_.showDemo) {
        returnToDemoAction_ = fileMenu->addAction(T("&Demo verisine dön"));
        returnToDemoAction_->setEnabled(!identity_.isDemo);
        connect(returnToDemoAction_, &QAction::triggered, this, [this] { returnToDemo(); });
    }
    if (actions_.deleteSource) {
        deleteSourceAction_ = fileMenu->addAction(T("Bu veri kaynağını &sil…"));
        deleteSourceAction_->setEnabled(!identity_.isDemo);
        connect(deleteSourceAction_, &QAction::triggered, this, [this] { deleteCurrentSource(); });
    }
    fileMenu->addSeparator();
    if (actions_.regenerateDemo) {
        QAction* regenerate = fileMenu->addAction(T("Demo verisini yeniden &oluştur"));
        connect(regenerate, &QAction::triggered, this, [this] { regenerateDemo(); });
        fileMenu->addSeparator();
    }
    // Tampon 7b: CSV dışa aktarma (ekranda görünen öncelik listesi).
    QAction* exportCsv = fileMenu->addAction(T("Öncelik listesini &CSV olarak dışa aktar…"));
    exportCsv->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    connect(exportCsv, &QAction::triggered, this, [this] { exportPriorityCsv(); });
    // Tampon 21f: tek sayfalık yönetici raporu (seçili dilde).
    QAction* report = fileMenu->addAction(T("&Yönetici raporu (PDF)…"));
    report->setShortcut(QKeySequence(QStringLiteral("Ctrl+P")));
    connect(report, &QAction::triggered, this, [this] { exportManagerReport(); });
    // Tampon 8: Soru çalışana ait; yönetici paneli cevap vermez. Bu pencere çalışan ekranını taklit eder.
    QAction* employee = fileMenu->addAction(T("Ç&alışan ekranı (simülasyon)…"));
    connect(employee, &QAction::triggered, this, [this] { openEmployeeScreen(); });
    fileMenu->addSeparator();
    QAction* quit = fileMenu->addAction(T("Çı&kış"));
    connect(quit, &QAction::triggered, this, &QWidget::close);
}

void MainWindow::reloadModules()
{
    // Doldururken her eklemede "seçim değişti" sinyali çıkmasın (gereksiz yeniden hesap).
    const QSignalBlocker blocker(moduleFilter_);   // RAII: kapsam bitince engel kalkar
    moduleFilter_->clear();
    moduleFilter_->addItem(T("Tüm modüller"), QVariant());   // boş veri = filtre yok
    for (const Module& module : dashboard_.modules(identity_.applicationId)) {
        moduleFilter_->addItem(toQString(module.name()), QVariant::fromValue<qlonglong>(*module.id()));
    }
}

std::optional<std::int64_t> MainWindow::selectedModuleId() const
{
    const QVariant selected = moduleFilter_->currentData();
    if (!selected.isValid()) {
        return std::nullopt;   // "Tüm modüller"
    }
    return selected.toLongLong();
}

void MainWindow::refresh(bool withTrend)
{
    // Üst çubuk: kaynak ve dönem (eski turuncu şeridin yerine; SİMÜLE VERİ etiketi Bölüm 10 gereği duruyor).
    pageSubtitle_->setText(identity_.organizationName + QStringLiteral(" · ") + identity_.applicationName
                           + T(" · Kaynak: ") + identity_.sourceName);
    simulatedChip_->setVisible(identity_.simulated);
    periodBox_->setToolTip(identity_.fullMonthPeriod
                               ? T("Analiz dönemi: %1 – %2").arg(formatDate(identity_.periodStart),
                                                                             formatDate(identity_.periodEnd.plusMinutes(-1)))
                               : T("Kısmi dönem (ayın tamamında veri yok): %1 – %2")
                                     .arg(formatDate(identity_.periodStart), formatDate(identity_.periodEnd.plusMinutes(-1))));

    const std::optional<Assumptions> assumptions = assumptions_.findByOrganization(identity_.organizationId);
    if (!assumptions.has_value()) {
        showError(T("Varsayımlar eksik"),
                  T("Bu kurum için saatlik maliyet girilmemiş. TL hesaplanamaz; "
                                 "önce varsayımları girip kaydedin."));
        return;
    }

    const std::optional<std::int64_t> moduleId = selectedModuleId();   // boş = tüm modüller

    // Adı "data" DEĞİL: QWidget'ın kendi "data" üyesini gizlerdi (uyarı C4458).
    DashboardData view;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const auto order = static_cast<PriorityOrder>(sortOrder_->currentData().toInt());
        view = dashboard_.build(identity_.applicationId, moduleId, identity_.periodStart, identity_.periodEnd, *assumptions, order);
        if (withTrend) {
            overview_->setTrend(dashboard_.buildTrend(identity_.applicationId, moduleId, identity_.periodStart,
                                                      identity_.periodEnd, *assumptions),
                                identity_.fullMonthPeriod ? T("önceki aya göre")
                                                          : T("önceki döneme göre"));
        }
        QApplication::restoreOverrideCursor();
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        showError(T("Hesaplama hatası"), QString::fromUtf8(e.what()));
        return;
    }

    // --- Ekran parçaları (Tampon 16): kartlar, öncelik listesi, sekmeler. Hepsi aynı veriyi
    //     alır; hangisinin ne çizdiğini MainWindow bilmez (IDashboardView).
    for (IDashboardView* part : views_) {
        part->showData(view);
    }

    // CSV dışa aktarma "ekranda ne varsa o"yu yazsın diye son hesap saklanır (karar 2).
    lastView_ = view;
    lastAssumptions_ = *assumptions;

    statusBar()->showMessage(T("Hesaplandı · saatlik ") + formatTl(assumptions->hourlyCost())
                             + T(" · yavaşlık eşiği ×") + formatNumber(assumptions->slownessThreshold(), 2));
}

void MainWindow::showSaveResult(const QStringList& changes, bool hadPrevious)
{
    // Tampon 10 (karar 1): "önce → sonra". Yıllık kaybın önceki değeri yeniden hesaptan ÖNCE alınır.
    const std::optional<double> previousLoss =
        lastView_ ? std::optional<double>(lastView_->annualizedWeightedLossTl) : std::nullopt;
    refresh();

    // Mesaj refresh'ten SONRA yazılır: refresh durum çubuğuna "Hesaplandı …" yazar (karar 4).
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm"));
    if (hadPrevious && changes.empty()) {
        statusBar()->showMessage(T("Değişiklik yok (%1): varsayımlar zaten bu değerlerde.").arg(time));
        return;
    }
    QString message = T("Kaydedildi (%1): ").arg(time) + changes.join(QStringLiteral("; "));
    if (previousLoss && lastView_) {
        message += T(". Yıllık kayıp %1 → %2.")
                       .arg(formatTl(*previousLoss), formatTl(lastView_->annualizedWeightedLossTl));
    }
    statusBar()->showMessage(message);
}

void MainWindow::regenerateDemo()
{
    const auto answer = QMessageBox::question(
        this, T("Demo verisi"),
        T("Tüm veriler silinip demo verisi yeniden oluşturulacak "
                       "(varsayımlardaki değişiklikler ve içe aktarılan veriler de silinir). Devam edilsin mi?"));
    if (answer != QMessageBox::Yes) {
        return;
    }
    DataIdentity identity;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        identity = actions_.regenerateDemo();
        QApplication::restoreOverrideCursor();
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        showError(T("Demo verisi oluşturulamadı"), QString::fromUtf8(e.what()));
        return;
    }
    applyIdentity(std::move(identity));
}

void MainWindow::applyIdentity(DataIdentity identity)
{
    // Yeni veri kaynağı: kurum/uygulama kimlikleri ve dönem değişir; filtre "Tüm modüller"e döner.
    identity_ = std::move(identity);
    assumptionsPanel_->setContext(identity_.organizationId, identity_.applicationId);
    reloadModules();
    assumptionsPanel_->setSelectedModule(std::nullopt, std::string());
    assumptionsPanel_->loadFromStore();
    if (returnToDemoAction_ != nullptr) {
        returnToDemoAction_->setEnabled(!identity_.isDemo);
    }
    if (deleteSourceAction_ != nullptr) {
        deleteSourceAction_->setEnabled(!identity_.isDemo);
    }
    reloadSources();
    reloadPeriods();
    refresh();
    // Tampon 21e: yeniden açılışta (ör. ayar değişince) aynı veri kaynağına dönülsün.
    AppSettings remembered = AppSettings::load();
    remembered.lastSource = identity_.organizationId;
    remembered.save();
}

namespace {

QDate toQDate(const DateTime& value)
{
    return QDate::fromString(QString::fromStdString(value.toString().substr(0, 10)), Qt::ISODate);
}

QString monthLabel(const AnalysisPeriod& period)
{
    const QDate date = toQDate(period.start);
    return monthYear(date.year(), date.month()) + (period.fullMonth ? QString() : T(" · kısmi"));
}

} // namespace

void MainWindow::reloadSources()
{
    if (!actions_.listSources) {
        sourceBox_->setVisible(false);
        return;
    }
    const QSignalBlocker blocker(sourceBox_);
    sources_ = actions_.listSources();
    sourceBox_->clear();
    for (const DataSourceEntry& entry : sources_) {
        sourceBox_->addItem(entry.label + (entry.identity.simulated ? T("  ·  simüle") : QString()),
                            QVariant::fromValue<qlonglong>(entry.identity.organizationId));
    }
    sourceBox_->setCurrentIndex(sourceBox_->findData(QVariant::fromValue<qlonglong>(identity_.organizationId)));
}

void MainWindow::reloadPeriods()
{
    const QSignalBlocker blocker(periodBox_);
    periodBox_->clear();
    periodOptions_.clear();
    const auto current = std::find_if(sources_.begin(), sources_.end(), [this](const DataSourceEntry& e) {
        return e.identity.organizationId == identity_.organizationId;
    });
    if (current != sources_.end() && current->firstAttempt && current->lastAttempt) {
        periodOptions_ = monthsInData(*current->firstAttempt, *current->lastAttempt);
    }
    // Gösterilen dönem bir takvim ayı değilse (veride tam ay yok: verinin tamamı) o da seçenek olarak eklenir.
    const bool matchesMonth = std::any_of(periodOptions_.begin(), periodOptions_.end(), [this](const AnalysisPeriod& p) {
        return p.start == identity_.periodStart && p.end == identity_.periodEnd;
    });
    if (!matchesMonth) {
        AnalysisPeriod shown;
        shown.start = identity_.periodStart;
        shown.end = identity_.periodEnd;
        shown.fullMonth = identity_.fullMonthPeriod;
        periodOptions_.insert(periodOptions_.begin(), shown);
    }
    for (std::size_t i = 0; i < periodOptions_.size(); ++i) {
        const AnalysisPeriod& p = periodOptions_[i];
        const bool isMonth = toQDate(p.start).day() == 1 && toQDate(p.end).day() == 1
                          && toQDate(p.start).addMonths(1) == toQDate(p.end);
        periodBox_->addItem(isMonth ? monthLabel(p)
                                    : formatDate(p.start) + QStringLiteral(" – ") + formatDate(p.end.plusMinutes(-1)),
                            static_cast<int>(i));
        if (p.start == identity_.periodStart && p.end == identity_.periodEnd) {
            periodBox_->setCurrentIndex(static_cast<int>(i));
        }
    }
}

void MainWindow::deleteCurrentSource()
{
    if (identity_.isDemo || !actions_.deleteSource) {
        return;
    }
    const auto answer = QMessageBox::question(
        this, T("Veri kaynağını sil"),
        T("\"%1\" ve bütün verisi (denemeler, sorunlar, düzeltme kayıtları, varsayımlar) silinecek. "
                       "Bu geri alınamaz. Devam edilsin mi?")
            .arg(identity_.organizationName));
    if (answer != QMessageBox::Yes) {
        return;
    }
    const QString name = identity_.organizationName;
    try {
        actions_.deleteSource(identity_.organizationId);
        applyIdentity(actions_.showDemo());
    } catch (const std::exception& e) {
        showError(T("Silinemedi"), QString::fromUtf8(e.what()));
        return;
    }
    statusBar()->showMessage(T("Silindi: %1. Demo verisi gösteriliyor.").arg(name));
}

void MainWindow::importFolder(ImportKind kind)
{
    const bool agent = kind == ImportKind::Agent;
    const QString folder = QFileDialog::getExistingDirectory(
        this,
        agent ? T("Ajan günlüklerinin klasörünü seç (<kod>.csv dosyaları, isteğe bağlı sorunlar.csv)")
              : T("CSV klasörünü seç (denemeler.csv ve isteğe bağlı sorunlar.csv)"),
        actions_.importStartFolder);
    if (folder.isEmpty()) {
        statusBar()->showMessage(T("İçe aktarma iptal edildi."), 5000);
        return;
    }
    ImportOutcome outcome;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        outcome = agent ? actions_.importAgentFolder(folder, identity_.organizationId)
                        : actions_.importFolder(folder, identity_.organizationId);
        QApplication::restoreOverrideCursor();
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        showError(T("İçe aktarılamadı"), QString::fromUtf8(e.what()));
        return;
    }
    if (!outcome.identity.has_value()) {
        // Karar 5: ya hepsi ya hiçbiri. Hatalar satır numarasıyla; fazlası sayıyla belirtilir.
        QString text = T("Hiçbir şey eklenmedi. Dosyalarda %1 hata var:\n\n").arg(outcome.totalErrors)
                     + outcome.errors.join(QStringLiteral("\n"));
        if (outcome.totalErrors > outcome.errors.size()) {
            text += T("\n… ve %1 hata daha.").arg(outcome.totalErrors - outcome.errors.size());
        }
        text += T("\n\nBiçim: docs/ICE_AKTARMA.md");
        QMessageBox::warning(this, T("İçe aktarma: hatalı veri"), text);
        return;
    }
    applyIdentity(*outcome.identity);
    statusBar()->showMessage(T("İçe aktarıldı: %1. Dönem: %2 – %3.")
                                 .arg(outcome.summary, formatDate(identity_.periodStart),
                                      formatDate(identity_.periodEnd.plusMinutes(-1))));
    QMessageBox::information(
        this, T("İçe aktarıldı"),
        T("%1\n\nKurum: %2\nAnaliz dönemi: %3 – %4%5\n\n"
                       "Varsayımlar (saatlik maliyet, katsayılar) önceki kurumdan kopyalandı; yatırım tutarı boş. "
                       "Varsayımlar bölümünden değiştirebilirsiniz.\n\n"
                       "KVKK: %6\n"
                       "Demo verisine dönmek için: Dosya → Demo verisine dön.")
            .arg(outcome.summary, identity_.organizationName, formatDate(identity_.periodStart),
                 formatDate(identity_.periodEnd.plusMinutes(-1)),
                 identity_.fullMonthPeriod ? QString()
                                           : T(" (veride tam ay yok: verinin tamamı kullanıldı)"),
                 // Neden ayrı metin: Ajan kodu kendisi rastgele üretir; CSV'de kodu kullanıcı yazar ve
                 // AppPulse adları maskeleyemez (uyarı orada gerekli, ajanda yanlış olurdu).
                 agent ? T("Ajan günlüklerinde kişi adı yok, yalnızca rastgele kodlar var. Panel kişi "
                                        "bazında bilgi göstermez.")
                       : T("\"kullanici_kodu\" kişi adı değil, anonim bir kod olmalı; AppPulse adları "
                                        "maskelemez.")));
}

void MainWindow::returnToDemo()
{
    try {
        applyIdentity(actions_.showDemo());
    } catch (const std::exception& e) {
        showError(T("Demo verisi bulunamadı"), QString::fromUtf8(e.what()));
        return;
    }
    statusBar()->showMessage(T("Demo verisine dönüldü. İçe aktarılan veri veritabanında duruyor."));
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
        showError(T("Kök neden kaydedilemedi"), QString::fromUtf8(e.what()));
    }
    QString message;
    if (changed) {
        message = T("%1: %2 → %3. Önerilen aksiyon artık \"%4\"; öncelik değişmedi "
                                 "(kök neden aksiyonu belirler, sırayı değil).")
                      .arg(toQString(before->title()), rootCauseLabel(before->rootCause()), rootCauseLabel(cause),
                           trApp(recommendActionFor(cause).title));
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

void MainWindow::changeEconomics(std::int64_t issueId, std::optional<double> solutionCost, std::optional<double> ratio)
{
    // Net faydanın ÖNCEKİ değeri (mesaj için), değişiklikten önce.
    std::optional<double> netBefore;
    if (lastView_) {
        for (const DashboardRow& row : lastView_->priorities) {
            if (row.item.issueId == issueId) {
                netBefore = row.netBenefitTl.expected;
            }
        }
    }
    EconomicsChange change;
    try {
        change = updateIssueEconomics(issues_, issueId, solutionCost, ratio);
    } catch (const std::exception& e) {
        showError(T("Değer kaydedilmedi"), QString::fromUtf8(e.what()));
        QMetaObject::invokeMethod(this, [this] { refresh(false); }, Qt::QueuedConnection);
        return;
    }
    // DİKKAT: Tablonun düzenleme sinyalinin içindeyiz; tabloyu yeniden kuran refresh kuyruğa konur
    // (kök neden değişikliğindeki gibi).
    QMetaObject::invokeMethod(
        this,
        [this, change, issueId, netBefore] {
            refresh();
            QString message = toQString(change.title) + QStringLiteral(": ");
            if (change.oldCost != change.newCost) {
                message += T("çözüm maliyeti %1 → %2").arg(formatTl(change.oldCost), formatTl(change.newCost));
            } else {
                message += T("giderilebilir oran %1 → %2")
                               .arg(formatNumber(change.oldRatio, 2), formatNumber(change.newRatio, 2));
            }
            if (lastView_ && netBefore) {
                for (const DashboardRow& row : lastView_->priorities) {
                    if (row.item.issueId == issueId) {
                        message += T("; net fayda %1 → %2 (%3)")
                                       .arg(formatTl(*netBefore), formatTl(row.netBenefitTl.expected),
                                            trApp(robustnessLabel(row.robustness)));
                    }
                }
            }
            statusBar()->showMessage(message + QStringLiteral("."));
        },
        Qt::QueuedConnection);
}

void MainWindow::exportManagerReport()
{
    if (!lastView_ || !lastAssumptions_) {
        showError(T("Dışa aktarılacak veri yok"), T("Önce rakamların hesaplanması gerekiyor (varsayımlar eksik olabilir)."));
        return;
    }
    const QString suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                            + QStringLiteral("/apppulse_rapor_%1.pdf")
                                  .arg(toQString(identity_.periodStart.toString().substr(0, 7)));
    const QString path = QFileDialog::getSaveFileName(this, T("Yönetici raporu (PDF)"), suggested,
                                                      T("PDF dosyası (*.pdf)"));
    if (path.isEmpty()) {
        statusBar()->showMessage(T("Dışa aktarma iptal edildi."), 5000);
        return;
    }
    QString error;
    if (!writeManagerReportPdf(path, managerReportHtml(*lastView_, identity_, *lastAssumptions_), &error)) {
        showError(T("Dosya yazılamadı"), error + T("\n\nDosya Excel'de açıksa kapatıp yeniden deneyin."));
        return;
    }
    statusBar()->showMessage(T("Rapor kaydedildi: %1").arg(QDir::toNativeSeparators(path)));
}

void MainWindow::exportPriorityCsv()
{
    if (!lastView_.has_value() || !lastAssumptions_.has_value()) {
        showError(T("Dışa aktarılacak veri yok"),
                  T("Önce rakamların hesaplanması gerekiyor (varsayımlar eksik olabilir)."));
        return;
    }

    // Önerilen yer: Belgeler klasörü + "apppulse_oncelik_<başlangıç>_<son gün>.csv".
    const QString suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/')
                            + toQString(suggestedCsvFileName(identity_.periodStart, identity_.periodEnd));
    const QString path = QFileDialog::getSaveFileName(this, T("Öncelik listesini CSV olarak dışa aktar"),
                                                      suggested, T("CSV dosyası (*.csv)"));
    if (path.isEmpty()) {
        // Kullanıcı vazgeçti. Yine de geri bildirim ver: "hiçbir şey olmadı" belirsizliği kalmasın.
        statusBar()->showMessage(T("Dışa aktarma iptal edildi."), 5000);
        return;
    }

    CsvReportContext context;
    context.organizationName = identity_.organizationName.toStdString();   // Qt 6: toStdString UTF-8 verir
    context.applicationName = identity_.applicationName.toStdString();
    context.sourceName = identity_.sourceName.toStdString();
    context.simulated = identity_.simulated;
    context.periodStart = identity_.periodStart;
    context.periodEnd = identity_.periodEnd;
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
        showError(T("Dosya yazılamadı"),
                  file.errorString()
                      + T("\n\nDosya Excel'de açıksa kapatıp yeniden deneyin."));
        return;
    }
    statusBar()->showMessage(T("Dışa aktarıldı: %1 (%2 sorun)")
                                 .arg(QDir::toNativeSeparators(path))
                                 .arg(lastView_->priorities.size()));
}

void MainWindow::openEmployeeScreen()
{
    const std::optional<Assumptions> assumptions = assumptions_.findByOrganization(identity_.organizationId);
    if (!assumptions.has_value()) {
        showError(T("Varsayımlar eksik"), T("Önce varsayımları girip kaydedin."));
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
        statusBar()->showMessage(T("Çalışan ekranında %1 cevap verildi; rakamlar güncellendi.")
                                     .arg(dialog.answeredCount()));
    }
}

void MainWindow::showError(const QString& title, const QString& message)
{
    QMessageBox::warning(this, title, message);
}

} // namespace apppulse::ui
