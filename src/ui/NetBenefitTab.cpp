#include "ui/NetBenefitTab.h"

#include "ui/DivergingRangeChart.h"
#include "ui/UiText.h"

#include <QVBoxLayout>

#include <vector>

namespace apppulse::ui {

using namespace apppulse::application;

NetBenefitTab::NetBenefitTab(QWidget* parent)
    : QWidget(parent)
{
    // Kenar boşluğu 0: Grafik eskiden doğrudan sekme sayfasıydı; görünüm aynı kalsın.
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    chart_ = new DivergingRangeChart;
    chart_->setTitle(QStringLiteral("İlk yıl net fayda, sorun başına (öncelik sırasıyla)"));
    chart_->setLegend(QStringLiteral("Kârlı (net fayda > 0)"), QStringLiteral("Zarar ettirir"),
                      QStringLiteral("Kötümser – iyimser aralık"));
    chart_->setEmptyText(QStringLiteral("Öncelik listesinde sorun yok"));
    layout->addWidget(chart_);
}

void NetBenefitTab::showData(const DashboardData& dashboard)
{
    std::vector<DivergingRangeChart::Row> rows;
    for (const DashboardRow& r : dashboard.priorities) {
        DivergingRangeChart::Row row;
        row.label = toQString(r.moduleName) + QStringLiteral(" · ") + toQString(r.item.title);
        row.value = r.netBenefitTl.expected;
        row.low = r.netBenefitTl.pessimistic;
        row.high = r.netBenefitTl.optimistic;
        row.valueText = formatTl(r.netBenefitTl.expected);
        row.tooltip = QStringLiteral("%1\nNet fayda (beklenen): %2\nKötümser: %3 · İyimser: %4\n"
                                     "Sağlamlık: %5\nÇözüm maliyeti: %6 · Geri ödeme: %7")
                          .arg(row.label, formatTl(r.netBenefitTl.expected), formatTl(r.netBenefitTl.pessimistic),
                               formatTl(r.netBenefitTl.optimistic), toQString(robustnessLabel(r.robustness)),
                               formatTl(r.item.solutionCostTl), formatPayback(r.item.payback));
        rows.push_back(std::move(row));
    }
    chart_->setRows(std::move(rows));
}

} // namespace apppulse::ui
