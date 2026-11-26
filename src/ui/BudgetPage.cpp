#include "ui/BudgetPage.h"

#include "application/BudgetPlanner.h"
#include "ui/Theme.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace apppulse::ui {

using namespace apppulse::application;

namespace {

enum Column { ColPick, ColIssue, ColModule, ColCost, ColSavings, ColNet, ColRobustness, ColumnCount };

// Küçük rakam kutusu: başlık, büyük değer, gri not.
QFrame* metricCard(const QString& title, QLabel*& value, QLabel*& note)
{
    auto* frame = new QFrame;
    frame->setObjectName(QStringLiteral("card"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 14, 18, 14);
    auto* titleLabel = new QLabel(title);
    titleLabel->setObjectName(QStringLiteral("kpiTitle"));
    value = new QLabel(QStringLiteral("—"));
    value->setObjectName(QStringLiteral("kpiValue"));
    note = new QLabel;
    note->setObjectName(QStringLiteral("muted"));
    layout->addWidget(titleLabel);
    layout->addWidget(value);
    layout->addWidget(note);
    return frame;
}

} // namespace

BudgetPage::BudgetPage(QWidget* parent)
    : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    // --- Bütçe girişi + üç rakam ---------------------------------------------------
    auto* top = new QHBoxLayout;
    top->setSpacing(16);
    Card input = createCard(QStringLiteral("Düzeltme bütçesi"),
                            QStringLiteral("Bu yıl düzeltmelere ayrılabilecek para (TL). \"En iyisini seç\": toplam "
                                           "çözüm maliyeti bütçeyi aşmayan ve ilk yıl net faydayı en yükselten "
                                           "düzeltmeler. Bütün kombinasyonlar denenir (20 adaya kadar kesin); net "
                                           "faydası eksi olan düzeltme hiç seçilmez. İşaretleri elle de "
                                           "değiştirebilirsiniz."));
    auto* inputRow = new QHBoxLayout;
    budgetInput_ = new QLineEdit(QStringLiteral("10.000"));
    budgetInput_->setPlaceholderText(QStringLiteral("ör. 10.000"));
    budgetInput_->setMinimumWidth(140);
    inputRow->addWidget(budgetInput_);
    inputRow->addWidget(new QLabel(currencySymbol()));
    auto* best = new QPushButton(QStringLiteral("En iyisini seç"));
    inputRow->addWidget(best);
    input.body->addLayout(inputRow);
    verdict_ = new QLabel;
    verdict_->setWordWrap(true);
    input.body->addWidget(verdict_);
    top->addWidget(input.frame, 3);
    top->addWidget(metricCard(QStringLiteral("Seçilen düzeltmeler"), selectedValue_, selectedNote_), 2);
    top->addWidget(metricCard(QStringLiteral("İlk yıl net fayda"), netValue_, netNote_), 2);
    top->addWidget(metricCard(QStringLiteral("Kalan yıllık kayıp"), remainingValue_, remainingNote_), 2);
    root->addLayout(top);

    // --- Açık sorunlar: işaretle ------------------------------------------------------
    Card list = createCard(QStringLiteral("Açık sorunlar"),
                           QStringLiteral("İşaretli olanlar yapılırsa: üstteki rakamlar. Maliyet tek seferlik; "
                                          "tasarruf yıllık; net fayda = tasarruf − maliyet (ilk yıl)."));
    table_ = createTable({QStringLiteral("Yap"), QStringLiteral("Sorun"), QStringLiteral("Modül"),
                          QStringLiteral("Maliyet"), QStringLiteral("Yıllık tasarruf"), QStringLiteral("Net fayda"),
                          QStringLiteral("Sağlamlık")});
    table_->horizontalHeader()->setSectionsClickable(false);
    list.body->addWidget(table_);
    root->addWidget(list.frame);
    root->addStretch(1);   // Tampon 21b: liste içerik kadar; boşluk altta

    connect(best, &QPushButton::clicked, this, [this] { selectBest(); });
    connect(budgetInput_, &QLineEdit::editingFinished, this, [this] { updateSummary(); });
    connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (filling_ || item->column() != ColPick) {
            return;
        }
        const std::int64_t id = item->data(Qt::UserRole).toLongLong();
        if (item->checkState() == Qt::Checked) {
            checked_.insert(id);
        } else {
            checked_.erase(id);
        }
        updateSummary();
    });
}

double BudgetPage::budget() const
{
    bool ok = false;
    const std::optional<double> value = parseAmount(budgetInput_->text(), ok);
    return ok && value ? std::max(0.0, *value) : 0.0;
}

std::vector<std::int64_t> BudgetPage::checkedIds() const
{
    return {checked_.begin(), checked_.end()};
}

void BudgetPage::showData(const DashboardData& dashboard)
{
    rows_ = dashboard.priorities;
    annualLossTl_ = dashboard.annualizedWeightedLossTl;
    // Artık listede olmayan sorunların işareti düşer (filtre değişti, sorun çözüldü).
    std::set<std::int64_t> still;
    for (const DashboardRow& r : rows_) {
        if (checked_.count(r.item.issueId) > 0) {
            still.insert(r.item.issueId);
        }
    }
    checked_ = std::move(still);

    filling_ = true;
    table_->setRowCount(static_cast<int>(rows_.size()));
    for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
        const DashboardRow& r = rows_[static_cast<std::size_t>(i)];
        auto* pick = new QTableWidgetItem;
        pick->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        pick->setData(Qt::UserRole, QVariant::fromValue<qlonglong>(r.item.issueId));
        pick->setCheckState(checked_.count(r.item.issueId) > 0 ? Qt::Checked : Qt::Unchecked);
        table_->setItem(i, ColPick, pick);
        table_->setItem(i, ColIssue, textItem(toQString(r.item.title)));
        table_->setItem(i, ColModule, textItem(toQString(r.moduleName)));
        table_->setItem(i, ColCost, numberItem(formatTl(r.item.solutionCostTl)));
        table_->setItem(i, ColSavings, numberItem(formatTl(r.item.expectedAnnualSavingsTl)));
        auto* net = numberItem(formatTl(r.netBenefitTl.expected));
        net->setForeground(r.netBenefitTl.expected > 0.0 ? theme::kGood : theme::kBad);
        table_->setItem(i, ColNet, net);
        auto* robustness = textItem(QStringLiteral("● ") + toQString(robustnessLabel(r.robustness)));
        robustness->setForeground(robustnessColor(r.robustness));
        table_->setItem(i, ColRobustness, robustness);
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(ColIssue, QHeaderView::Stretch);
    filling_ = false;
    if (!initialized_) {   // ilk açılışta sayfa boş durmasın: varsayılan bütçenin en iyi seçimi hazır gelir
        initialized_ = true;
        selectBest();
        return;
    }
    updateSummary();
}

void BudgetPage::selectBest()
{
    const BudgetPlan plan = planWithinBudget(rows_, budget());
    checked_ = {plan.best.issueIds.begin(), plan.best.issueIds.end()};
    filling_ = true;
    for (int i = 0; i < table_->rowCount(); ++i) {
        QTableWidgetItem* pick = table_->item(i, ColPick);
        pick->setCheckState(checked_.count(pick->data(Qt::UserRole).toLongLong()) > 0 ? Qt::Checked : Qt::Unchecked);
    }
    filling_ = false;
    updateSummary();
}

void BudgetPage::updateSummary()
{
    const double limit = budget();
    const BudgetSelection mine = evaluateSelection(rows_, checkedIds(), limit);
    const BudgetPlan best = planWithinBudget(rows_, limit);

    selectedValue_->setText(QString::number(mine.issueIds.size()));
    selectedNote_->setText(QStringLiteral("%1 / bütçe %2").arg(formatTl(mine.costTl), formatTl(limit)));
    selectedNote_->setStyleSheet(mine.withinBudget ? QString() : QStringLiteral("color: %1; font-weight: 600;").arg(theme::kBad.name()));
    netValue_->setText((mine.netBenefitTl.expected >= 0.0 ? QStringLiteral("+") : QString())
                       + formatTl(mine.netBenefitTl.expected));
    netNote_->setText(QStringLiteral("aralık %1 … %2")
                          .arg(formatTl(mine.netBenefitTl.pessimistic), formatTl(mine.netBenefitTl.optimistic)));
    remainingValue_->setText(formatTl(std::max(0.0, annualLossTl_ - mine.annualSavingsTl)));
    remainingNote_->setText(QStringLiteral("şu an %1 / yıl").arg(formatTl(annualLossTl_)));

    // Karşılaştırma: senin seçimin en iyi kombinasyonla aynı mı?
    QString text;
    QColor color = theme::kMuted;
    if (!mine.withinBudget) {
        text = QStringLiteral("Bütçe %1 aşıldı.").arg(formatTl(mine.costTl - limit));
        color = theme::kBad;
    } else if (best.best.issueIds.empty()) {
        text = QStringLiteral("Bu bütçeyle kârlı bir düzeltme yok.");
    } else if (mine.issueIds == best.best.issueIds) {
        text = QStringLiteral("✓ Bu bütçeyle en iyi seçim%1.")
                   .arg(best.approximate ? QStringLiteral(" (yaklaşık: aday 20'den fazla)") : QString());
        color = theme::kGood;
    } else {
        text = QStringLiteral("En iyi kombinasyon: %1 düzeltme, +%2 (%3 daha fazla).")
                   .arg(best.best.issueIds.size())
                   .arg(formatTl(best.best.netBenefitTl.expected),
                        formatTl(best.best.netBenefitTl.expected - mine.netBenefitTl.expected));
        color = theme::kAccent;
    }
    verdict_->setText(text);
    verdict_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(color.name()));
}

} // namespace apppulse::ui
