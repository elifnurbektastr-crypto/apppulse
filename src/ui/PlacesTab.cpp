#include "ui/PlacesTab.h"

#include "ui/Theme.h"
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

namespace {

constexpr int kChartBars = 8;   // grafik en çok kaybettiren 8 yeri gösterir (tablo hepsini)

QString placeName(const PlaceLoss& place)
{
    return toQString(place.moduleName) + QStringLiteral(" · ") + toQString(place.taskType);
}

QString joinedIssues(const PlaceLoss& place)
{
    QStringList titles;
    for (const std::string& title : place.issueTitles) {
        titles << toQString(title);
    }
    return titles.isEmpty() ? QStringLiteral("— (yalnızca sınıflandırılmamış)") : titles.join(QStringLiteral(", "));
}

} // namespace (anonim)

PlacesTab::PlacesTab(QWidget* parent)
    : QWidget(parent)
{
    auto* row = new QHBoxLayout(this);
    chart_ = new RankedBarChart;
    chart_->setTitle(QStringLiteral("Yıllık kayıp, yere göre (modül · ekran / iş türü)"));
    chart_->setEmptyText(QStringLiteral("Bu seçimde kayıp yok"));
    row->addWidget(chart_, 2);
    auto* right = new QVBoxLayout;
    row->addLayout(right, 3);
    table_ = createTable({QStringLiteral("Modül"), QStringLiteral("Ekran / iş türü"), QStringLiteral("Deneme"),
                          QStringLiteral("Kayıp (dönem)"), QStringLiteral("Yıllık kayıp"), QStringLiteral("Pay"),
                          QStringLiteral("Sorunlar")});
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    table_->horizontalHeaderItem(3)->setToolTip(QStringLiteral("Dönemdeki ölçülen + tahmini kayıp süre"));
    right->addWidget(table_);
    summary_ = new QLabel;
    summary_->setWordWrap(true);
    summary_->setStyleSheet("font-weight: bold;");
    right->addWidget(summary_);
    right->addWidget(createNote(QStringLiteral(
        "Yer: Kaybın gerçekleştiği modül ve ekran / iş türü (ajanın eşlediği ekranlar ya da CSV'deki iş türü). "
        "Kişi bazında bilgi yoktur. Sınıflandırılmamış kayıp da yerine yazılır; bu yüzden yerlerin toplamı yıllık "
        "kayıp kartıyla aynıdır.")));
}

void PlacesTab::showData(const DashboardData& dashboard)
{
    const std::vector<PlaceLoss>& places = dashboard.lossByPlace;
    table_->setRowCount(static_cast<int>(places.size()));
    for (int row = 0; row < static_cast<int>(places.size()); ++row) {
        const PlaceLoss& place = places[static_cast<std::size_t>(row)];
        table_->setItem(row, 0, textItem(toQString(place.moduleName)));
        table_->setItem(row, 1, textItem(toQString(place.taskType)));
        table_->setItem(row, 2, numberItem(QString::number(place.attemptCount)));
        table_->setItem(row, 3, numberItem(formatNumber(place.periodLostMinutes / 60.0, 1) + QStringLiteral(" saat")));
        table_->setItem(row, 4, numberItem(formatTl(place.annualizedWeightedLossTl)));
        table_->setItem(row, 5, numberItem(formatPercent(place.share)));
        auto* issues = textItem(joinedIssues(place));
        issues->setToolTip(issues->text());
        table_->setItem(row, 6, issues);
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);

    std::vector<RankedBarChart::Bar> bars;
    for (std::size_t i = 0; i < places.size() && i < static_cast<std::size_t>(kChartBars); ++i) {
        const PlaceLoss& place = places[i];
        if (place.annualizedWeightedLossTl <= 0.0) {
            continue;
        }
        RankedBarChart::Bar bar;
        bar.label = placeName(place);
        bar.value = place.annualizedWeightedLossTl;
        bar.valueText = formatTl(place.annualizedWeightedLossTl)
                      + (place.share ? QStringLiteral(" · ") + formatPercent(place.share) : QString());
        bar.tooltip = QStringLiteral("%1\nYıllık kayıp: %2\nDönemde %3 deneme, %4 saat kayıp\nSorunlar: %5")
                          .arg(bar.label, formatTl(place.annualizedWeightedLossTl), QString::number(place.attemptCount),
                               formatNumber(place.periodLostMinutes / 60.0, 1), joinedIssues(place));
        bars.push_back(std::move(bar));
    }
    chart_->setBars(std::move(bars));

    summary_->setText(places.empty() || places.front().annualizedWeightedLossTl <= 0.0
                          ? QStringLiteral("Bu seçimde kayıp yok.")
                          : QStringLiteral("En çok kaybettiren yer: %1 (yılda %2, kaybın %3'i).")
                                .arg(placeName(places.front()), formatTl(places.front().annualizedWeightedLossTl),
                                     formatPercent(places.front().share)));
}

} // namespace apppulse::ui
