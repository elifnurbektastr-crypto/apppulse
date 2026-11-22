#include "ui/RootCauseTab.h"

#include "ui/RankedBarChart.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include <vector>

namespace apppulse::ui {

using namespace apppulse::application;

RootCauseTab::RootCauseTab(QWidget* parent)
    : QWidget(parent)
{
    auto* row = new QHBoxLayout(this);
    chart_ = new RankedBarChart;
    chart_->setTitle(QStringLiteral("Yıllık kayıp, kök nedene göre (güven ağırlıklı)"));
    chart_->setEmptyText(QStringLiteral("Sınıflandırılmış kayıp yok"));
    row->addWidget(chart_, 2);
    auto* right = new QVBoxLayout;
    row->addLayout(right, 3);
    table_ = createTable({QStringLiteral("Kök neden"), QStringLiteral("Yıllık kayıp"), QStringLiteral("Pay"),
                          QStringLiteral("Sorun"), QStringLiteral("Önerilen aksiyon")});
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    right->addWidget(table_);
    nonTechnicalLabel_ = new QLabel;
    nonTechnicalLabel_->setWordWrap(true);
    nonTechnicalLabel_->setStyleSheet("font-weight: bold; color: #1d2b4f;");
    right->addWidget(nonTechnicalLabel_);
}

void RootCauseTab::showData(const DashboardData& dashboard)
{
    table_->setRowCount(static_cast<int>(dashboard.lossByRootCause.size()));
    for (int row = 0; row < static_cast<int>(dashboard.lossByRootCause.size()); ++row) {
        const RootCauseLoss& entry = dashboard.lossByRootCause[static_cast<std::size_t>(row)];
        table_->setItem(row, 0, textItem(rootCauseLabel(entry.rootCause)));
        table_->setItem(row, 1, numberItem(formatTl(entry.annualizedWeightedLossTl)));
        table_->setItem(row, 2, numberItem(formatPercent(entry.share)));
        table_->setItem(row, 3, numberItem(QString::number(entry.issueCount)));
        auto* action = textItem(toQString(entry.action.title) + QStringLiteral(" — ") + toQString(entry.action.owner));
        action->setToolTip(toQString(entry.action.description));
        table_->setItem(row, 4, action);
    }
    table_->resizeColumnsToContents();
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);

    // Grafik: Kaybı 0 olan kök nedenler çubuksuz ama etiketli görünür ("bu nedenden kayıp yok"
    // da bir bilgi). Hiç sınıflandırılmış kayıp yoksa grafik boş durum yazısını gösterir.
    std::vector<RankedBarChart::Bar> bars;
    bool anyLoss = false;
    for (const RootCauseLoss& entry : dashboard.lossByRootCause) {
        anyLoss = anyLoss || entry.annualizedWeightedLossTl > 0.0;
        RankedBarChart::Bar bar;
        bar.label = rootCauseLabel(entry.rootCause);
        bar.value = entry.annualizedWeightedLossTl;
        bar.valueText = formatTl(entry.annualizedWeightedLossTl)
                      + (entry.share ? QStringLiteral(" · ") + formatPercent(entry.share) : QString());
        bar.tooltip = QStringLiteral("%1\nYıllık kayıp: %2\nPay: %3\nSorun sayısı: %4\nÖnerilen aksiyon: %5")
                          .arg(bar.label, formatTl(entry.annualizedWeightedLossTl), formatPercent(entry.share),
                               QString::number(entry.issueCount), toQString(entry.action.title));
        bars.push_back(std::move(bar));
    }
    if (!anyLoss) {
        bars.clear();
    }
    chart_->setBars(std::move(bars));

    // Pay, sorunlara atanmış kayba göredir; sorunu belirsiz kaybın nedeni bilinmez.
    nonTechnicalLabel_->setText(
        dashboard.nonTechnicalShare
            // Not: "%56'sı" gibi bir ek sayıya göre değiştiği için cümle eksiz kuruldu.
            ? QStringLiteral("Sınıflandırılmış kayıpta teknik olmayan pay: ") + formatPercent(dashboard.nonTechnicalShare)
                  + QStringLiteral(". Her yavaşlık \"kodu düzeltin\" demek değildir.")
            : QStringLiteral("Bu seçimde sorunlara atanmış kayıp yok."));
}

} // namespace apppulse::ui
