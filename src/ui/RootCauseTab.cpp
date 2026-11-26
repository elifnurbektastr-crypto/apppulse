#include "ui/RootCauseTab.h"

#include "ui/RankedBarChart.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include <optional>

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
    // Tampon 20a: İki pay da adıyla. Genel bakıştaki halka TOPLAM kayba göre; burada ikisi yan yana.
    table_ = createTable({QStringLiteral("Kök neden"), QStringLiteral("Yıllık kayıp"), QStringLiteral("Toplamdaki pay"),
                          QStringLiteral("Nedeni bilinende pay"), QStringLiteral("Sorun"),
                          QStringLiteral("Önerilen aksiyon")});
    table_->horizontalHeaderItem(2)->setToolTip(
        QStringLiteral("Yıllık toplam kayba göre (Genel bakıştaki halka ile aynı). Toplam = kök nedenler + "
                       "belirsiz + çözülmüş sorunlar."));
    table_->horizontalHeaderItem(3)->setToolTip(
        QStringLiteral("Yalnızca açık sorunlara atanmış kayba göre (belirsiz ve çözülmüş kayıp hariç)."));
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    right->addWidget(table_);
    nonTechnicalLabel_ = new QLabel;
    nonTechnicalLabel_->setWordWrap(true);
    nonTechnicalLabel_->setStyleSheet("font-weight: 600;");
    right->addWidget(nonTechnicalLabel_);
}

namespace {

// Yıllık toplam kayba göre pay (Genel bakıştaki halka ile aynı payda).
std::optional<double> shareOfTotal(double value, const DashboardData& dashboard)
{
    if (dashboard.annualizedWeightedLossTl <= 0.0) {
        return std::nullopt;
    }
    return value / dashboard.annualizedWeightedLossTl;
}

} // namespace

void RootCauseTab::showData(const DashboardData& dashboard)
{
    table_->setRowCount(static_cast<int>(dashboard.lossByRootCause.size()));
    for (int row = 0; row < static_cast<int>(dashboard.lossByRootCause.size()); ++row) {
        const RootCauseLoss& entry = dashboard.lossByRootCause[static_cast<std::size_t>(row)];
        table_->setItem(row, 0, textItem(rootCauseLabel(entry.rootCause)));
        table_->setItem(row, 1, numberItem(formatTl(entry.annualizedWeightedLossTl)));
        table_->setItem(row, 2, numberItem(formatPercent(shareOfTotal(entry.annualizedWeightedLossTl, dashboard))));
        table_->setItem(row, 3, numberItem(formatPercent(entry.share)));
        table_->setItem(row, 4, numberItem(QString::number(entry.issueCount)));
        auto* action = textItem(toQString(entry.action.title) + QStringLiteral(" — ") + toQString(entry.action.owner));
        action->setToolTip(toQString(entry.action.description));
        table_->setItem(row, 5, action);
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);

    // Grafik: Kaybı 0 olan kök nedenler çubuksuz ama etiketli görünür ("bu nedenden kayıp yok"
    // da bir bilgi). Hiç sınıflandırılmış kayıp yoksa grafik boş durum yazısını gösterir.
    std::vector<RankedBarChart::Bar> bars;
    bool anyLoss = false;
    for (const RootCauseLoss& entry : dashboard.lossByRootCause) {
        anyLoss = anyLoss || entry.annualizedWeightedLossTl > 0.0;
        RankedBarChart::Bar bar;
        bar.label = rootCauseLabel(entry.rootCause);
        bar.value = entry.annualizedWeightedLossTl;
        const std::optional<double> ofTotal = shareOfTotal(entry.annualizedWeightedLossTl, dashboard);
        bar.valueText = formatTl(entry.annualizedWeightedLossTl)
                      + (ofTotal ? QStringLiteral(" · ") + formatPercent(ofTotal) : QString());
        bar.tooltip = QStringLiteral("%1\nYıllık kayıp: %2\nToplamdaki pay: %3 · nedeni bilinende: %4\n"
                                     "Sorun sayısı: %5\nÖnerilen aksiyon: %6")
                          .arg(bar.label, formatTl(entry.annualizedWeightedLossTl), formatPercent(ofTotal),
                               formatPercent(entry.share), QString::number(entry.issueCount),
                               toQString(entry.action.title));
        bars.push_back(std::move(bar));
    }
    if (!anyLoss) {
        bars.clear();
    }
    chart_->setBars(std::move(bars));

    // Pay, sorunlara atanmış kayba göredir; sorunu belirsiz kaybın nedeni bilinmez.
    // Tampon 20a: Toplamın parçaları açıkça (halka ile aynı sayılar).
    double causes = 0.0;
    for (const RootCauseLoss& entry : dashboard.lossByRootCause) {
        causes += entry.annualizedWeightedLossTl;
    }
    nonTechnicalLabel_->setText(
        QStringLiteral("Toplam %1 = kök nedenler %2 + belirsiz %3 + çözülmüş sorunlar %4.")
            .arg(formatTl(dashboard.annualizedWeightedLossTl), formatTl(causes),
                 formatTl(dashboard.unclassifiedAnnualizedLossTl), formatTl(dashboard.resolvedAnnualizedLossTl))
        + (dashboard.nonTechnicalShare
               // Not: "%56'sı" gibi bir ek sayıya göre değiştiği için cümle eksiz kuruldu.
               ? QStringLiteral("\nNedeni bilinen kayıpta teknik olmayan pay: ")
                     + formatPercent(dashboard.nonTechnicalShare)
                     + QStringLiteral(". Her yavaşlık \"kodu düzeltin\" demek değildir.")
               : QString()));
}

} // namespace apppulse::ui
