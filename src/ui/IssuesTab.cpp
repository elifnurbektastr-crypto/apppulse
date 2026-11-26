#include "ui/IssuesTab.h"

#include "application/DisplayNames.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace apppulse::ui {

using namespace apppulse::application;

IssuesTab::IssuesTab(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    table_ = createTable({QStringLiteral("#"), QStringLiteral("Modül"), QStringLiteral("Sorun"),
                          QStringLiteral("Kök neden"), QStringLiteral("Yıllık kayıp"),
                          QStringLiteral("Öncelik listesinde"), QStringLiteral("Karşılaştırmalı kontrol"),
                          QStringLiteral("Oran")});
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(table_);
    // Tampon 9 (Bölüm 7.3): Atamanın ikinci, bağımsız yoldan kontrolü.
    layout->addWidget(createNote(QStringLiteral(
        "Karşılaştırmalı kontrol: Aynı iş türünde hatalı ve hatasız denemelerin medyan süre farkı × hatalı deneme "
        "sayısı, soruna atanan ölçülmüş kayıpla karşılaştırılır (oran = atanan ÷ karşılaştırmalı; 0,67 – 1,5 arası "
        "tutarlı). İki yöntem birbirine yakınsa atama güvenilirdir. Fark bir korelasyondur, kesin neden değildir: "
        "hatalı denemeler başka bir nedenle de yavaş olabilir. \"Atama düşük\" çıkarsa fark kayba tahmin olarak "
        "eklenir (Uyarı sütunu); diğer sonuçlar öncelik sırasını ve TL rakamlarını değiştirmez. "
        "\"Belirsiz (birlikte görülüyor)\": Sorun çoğunlukla başka bir sorunla aynı denemede görüldüğü için "
        "kaybı ondan ayrılamadı; kontrol yorumlanamaz.")));
}

void IssuesTab::showData(const DashboardData& dashboard)
{
    // Son sütun, sorunun öncelik listesindeki yeri: "en pahalı ≠ en öncelikli" yan yana görünsün.
    // Öncelik listesi seçili sıralamaya (net fayda / geri ödeme) göredir.
    table_->setRowCount(static_cast<int>(dashboard.issuesByLoss.size()));
    for (int row = 0; row < static_cast<int>(dashboard.issuesByLoss.size()); ++row) {
        const DashboardRow& r = dashboard.issuesByLoss[static_cast<std::size_t>(row)];
        table_->setItem(row, 0, numberItem(QString::number(row + 1)));
        table_->setItem(row, 1, textItem(toQString(r.moduleName)));
        table_->setItem(row, 2, textItem(toQString(r.item.title)));
        table_->setItem(row, 3, textItem(rootCauseLabel(r.item.rootCause)));
        table_->setItem(row, 4, numberItem(formatTl(r.item.annualizedWeightedLossTl)));

        const auto inPlan = std::find_if(dashboard.priorities.begin(), dashboard.priorities.end(),
            [&r](const DashboardRow& p) { return p.item.issueId == r.item.issueId; });
        const int priorityRank = static_cast<int>(inPlan - dashboard.priorities.begin()) + 1;
        table_->setItem(row, 5, numberItem(QString::number(priorityRank) + QStringLiteral(". sırada")));

        // Karşılaştırmalı kontrol: etiket + oran; ipucunda medyanlar ve deneme sayıları.
        const ComparativeCheck& check = r.comparative;
        QString tooltip = QStringLiteral("Atanan ölçülmüş kayıp: %1 dk\nKarşılaştırmalı tahmin: %2 dk")
                              .arg(formatNumber(check.assignedMinutes, 0), formatNumber(check.comparativeMinutes, 0));
        for (const ComparisonPart& part : check.parts) {
            tooltip += QStringLiteral("\n%1: hatasız %2 deneme (medyan %3 dk), hatalı %4 deneme (medyan %5 dk)%6")
                           .arg(toQString(part.taskType), QString::number(part.cleanCount),
                                part.cleanMedian ? formatNumber(*part.cleanMedian, 1) : QStringLiteral("—"),
                                QString::number(part.errorCount),
                                part.errorMedian ? formatNumber(*part.errorMedian, 1) : QStringLiteral("—"),
                                part.sufficient ? QString() : QStringLiteral(" — yetersiz veri"));
        }
        if (check.consistency == Consistency::Inseparable) {
            tooltip = unseparatedTooltip() + QStringLiteral("\n\n") + tooltip;
        }
        if (r.comparativeAdjustmentAnnualTl > 0.0) {
            tooltip = adjustedTooltip() + QStringLiteral("\nEklenen: ") + formatTl(r.comparativeAdjustmentAnnualTl)
                    + QStringLiteral("/yıl (tahmin).\n\n") + tooltip;
        }
        auto* label = textItem(toQString(consistencyName(check.consistency)));
        label->setToolTip(tooltip);
        if (check.consistency == Consistency::AssignmentHigh || check.consistency == Consistency::AssignmentLow
            || check.consistency == Consistency::Inseparable) {
            QFont bold = label->font();
            bold.setBold(true);   // dikkat isteyen durum; renk değil kalınlık (renk tek başına anlam taşımasın)
            label->setFont(bold);
        }
        table_->setItem(row, 6, label);
        auto* ratio = numberItem(check.ratio ? formatNumber(*check.ratio, 2) : QStringLiteral("—"));
        ratio->setToolTip(tooltip);
        table_->setItem(row, 7, ratio);
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
}

} // namespace apppulse::ui
