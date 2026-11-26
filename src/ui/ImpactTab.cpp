#include "ui/ImpactTab.h"

#include "ui/UiText.h"
#include "ui/UiWidgets.h"
#include "ui/WeeklyTrendChart.h"

#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace apppulse::ui {

using namespace apppulse::application;

ImpactTab::ImpactTab(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    chart_ = new WeeklyTrendChart;
    chart_->setLegend(QStringLiteral("Düzeltmeden önce"), QStringLiteral("Düzeltmeden sonra"));
    chart_->setEmptyText(QStringLiteral("Seçili modüllerde uygulanmış iyileştirme yok"));
    layout->addWidget(chart_, 3);
    table_ = createTable({QStringLiteral("Sorun"), QStringLiteral("Uygulama"), QStringLiteral("Önce (%1/yıl)").arg(currencySymbol()),
                          QStringLiteral("Sonra (%1/yıl)").arg(currencySymbol()), QStringLiteral("Gerçekleşen tasarruf"),
                          QStringLiteral("Tahmini tasarruf"), QStringLiteral("Gerçekleşme")});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setMaximumHeight(80);   // genelde 1-2 satır (fazlası kaydırılır); yeri grafik alsın
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] { showTrend(table_->currentRow()); });
    layout->addWidget(table_, 1);
    layout->addWidget(createNote(QStringLiteral(
        "Pencereler: uygulama tarihinden önceki ve sonraki 30'ar gün (veri yetmezse kısalır). "
        "Önce/sonra farkı bir korelasyondur, kesin neden değildir: aynı dönemde başka değişiklikler de olmuş olabilir.")));
}

void ImpactTab::showData(const DashboardData& dashboard)
{
    table_->setRowCount(static_cast<int>(dashboard.interventions.size()));
    for (int row = 0; row < static_cast<int>(dashboard.interventions.size()); ++row) {
        const InterventionImpact& impact = dashboard.interventions[static_cast<std::size_t>(row)];
        auto* issue = textItem(toQString(impact.issueTitle));
        if (impact.note) {
            issue->setToolTip(toQString(*impact.note));
        }
        table_->setItem(row, 0, issue);
        table_->setItem(row, 1, textItem(formatDate(impact.appliedAt)));

        auto* before = numberItem(formatTl(impact.beforeAnnualLossTl));
        before->setToolTip(formatNumber(impact.beforeDays, 0) + QStringLiteral(" gün, ")
                           + QString::number(impact.beforeAttempts) + QStringLiteral(" deneme"));
        auto* after = numberItem(formatTl(impact.afterAnnualLossTl));
        after->setToolTip(formatNumber(impact.afterDays, 0) + QStringLiteral(" gün, ")
                          + QString::number(impact.afterAttempts) + QStringLiteral(" deneme"));
        table_->setItem(row, 2, before);
        table_->setItem(row, 3, after);
        table_->setItem(row, 4, numberItem(formatTl(impact.realizedAnnualSavingsTl)));
        table_->setItem(row, 5, numberItem(formatTl(impact.estimatedAnnualSavingsTl)));

        auto* rate = numberItem(impact.realizationRate ? formatPercent(impact.realizationRate)
                                                       : QStringLiteral("yetersiz veri"));
        rate->setToolTip(QStringLiteral("Gerçekleşen / tahmini tasarruf. Yetersiz veri: pencerelerden birinde "
                                        "14 günden az veri ya da 20'den az deneme var."));
        QFont rateFont = rate->font();
        rateFont.setBold(true);
        rate->setFont(rateFont);
        table_->setItem(row, 6, rate);
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);

    // Grafik: ilk satır seçili başlar (seçim değişince itemSelectionChanged grafiği çizer).
    interventions_ = dashboard.interventions;
    if (interventions_.empty()) {
        showTrend(-1);
    } else {
        table_->selectRow(0);
        showTrend(0);   // seçim zaten 0 idiyse sinyal gelmez; yine de çiz
    }
}

void ImpactTab::showTrend(int row)
{
    if (row < 0 || row >= static_cast<int>(interventions_.size())) {
        chart_->setTitle(QStringLiteral("Haftalık kayıp"));
        chart_->setSeries({}, 0.0, QString());
        return;
    }
    const InterventionImpact& impact = interventions_[static_cast<std::size_t>(row)];
    chart_->setTitle(QStringLiteral("Haftalık kayıp: %1 (%2, güven ağırlıklı, tam haftalar)")
                         .arg(toQString(impact.issueTitle), currencySymbol()));

    constexpr double kMinutesPerWeek = 7.0 * 24.0 * 60.0;
    std::vector<WeeklyTrendChart::Point> points;
    for (const WeeklyLoss& week : impact.weekly) {
        WeeklyTrendChart::Point point;
        point.axisLabel = formatDate(week.weekStart).left(5);   // "09.11"
        point.value = week.weightedLossTl;
        point.afterEvent = !(week.weekStart < impact.appliedAt);
        point.tooltip = QStringLiteral("Hafta %1 – %2\nKayıp: %3\nModüldeki deneme: %4\n%5")
                            .arg(formatDate(week.weekStart),
                                 formatDate(week.weekStart.plusMinutes(kMinutesPerWeek - 1.0)),
                                 formatTl(week.weightedLossTl), QString::number(week.attempts),
                                 point.afterEvent ? QStringLiteral("Düzeltmeden sonra")
                                                  : QStringLiteral("Düzeltmeden önce"));
        points.push_back(std::move(point));
    }
    // İşaretin yeri hafta cinsinden: ilk haftanın başından uygulama tarihine geçen süre / 7 gün.
    const double eventPosition = impact.weekly.empty()
        ? -1.0
        : impact.weekly.front().weekStart.minutesUntil(impact.appliedAt) / kMinutesPerWeek;
    QString eventLabel = QStringLiteral("Düzeltildi: ") + formatDate(impact.appliedAt);
    if (impact.note) {
        eventLabel += QStringLiteral(" — ") + toQString(*impact.note);
    }
    chart_->setSeries(std::move(points), eventPosition, eventLabel);
}

} // namespace apppulse::ui
