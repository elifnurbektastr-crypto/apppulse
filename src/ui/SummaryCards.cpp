#include "ui/SummaryCards.h"

#include "application/DisplayNames.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QHBoxLayout>
#include <QLabel>

namespace apppulse::ui {

using namespace apppulse::application;

SummaryCards::SummaryCards(QWidget* parent)
    : QWidget(parent)
{
    // Kenar boşluğu 0: Kartlar eskiden ana düzenin içindeki bir satırdı; görünüm aynı kalsın.
    auto* cards = new QHBoxLayout(this);
    cards->setContentsMargins(0, 0, 0, 0);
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
}

void SummaryCards::showData(const DashboardData& dashboard)
{
    annualLossValue_->setText(formatTl(dashboard.annualizedWeightedLossTl));
    // Tampon 14 (S4): Yıla çevirmede kullanılan hacim ve kaynağı; dönem tipik değilse uyarı.
    const QString volumeNote = toQString(annualVolumeNote(dashboard.volumes));
    annualLossNote_->setText(QStringLiteral("Senaryo aralığı: ") + formatTl(dashboard.annualLossRangeTl.pessimistic)
                             + QStringLiteral(" – ") + formatTl(dashboard.annualLossRangeTl.optimistic)
                             + (volumeNote.isEmpty() ? QString() : QStringLiteral("\n") + volumeNote));
    QString volumeTip = QStringLiteral("Yıllık kayıp = dönem kaybı × (yıllık iş sayısı ÷ dönemdeki iş sayısı).");
    for (const ModuleVolume& m : dashboard.volumes) {
        volumeTip += QStringLiteral("\n%1: %2 iş/yıl (%3), dönemde %4 iş")
                         .arg(toQString(m.moduleName), formatNumber(m.volume.annualAttempts, 0),
                              toQString(volumeSourceText(m.volume)), QString::number(m.volume.periodAttempts));
        if (m.volume.seasonalityWarning && m.volume.intensityRatio) {
            volumeTip += QStringLiteral(" — dönem tipik olmayabilir (%1 kat)").arg(formatNumber(*m.volume.intensityRatio, 2));
        }
    }
    annualLossNote_->setToolTip(volumeTip);
    annualLossValue_->setToolTip(volumeTip);
    periodLossValue_->setText(formatNumber(dashboard.periodLostHours, 1) + QStringLiteral(" saat"));
    reliabilityValue_->setText(QStringLiteral("Ölçüm ") + formatPercent(dashboard.measuredShare)
                               + QStringLiteral(" · Ağırlık ") + formatPercent(dashboard.weightedToRawRatio));
    unclassifiedValue_->setText(formatTl(dashboard.unclassifiedAnnualizedLossTl));

    // İş birimi 5: Yatırım girilmemişse oran gösterilmez (uydurulmaz).
    if (dashboard.leakage) {
        leakageValue_->setText(formatPercent(dashboard.leakage->expected, 1) + QStringLiteral(" / yıl"));
        leakageNote_->setText((dashboard.leakageIsModuleContribution ? QStringLiteral("Bu modülün katkısı · ")
                                                                    : QString())
                              + QStringLiteral("aralık ") + formatPercent(dashboard.leakage->pessimistic, 1)
                              + QStringLiteral(" – ") + formatPercent(dashboard.leakage->optimistic, 1)
                              + QStringLiteral(" · yatırım ") + formatTl(*dashboard.investmentTl));
    } else {
        leakageValue_->setText(QStringLiteral("—"));
        leakageNote_->setText(QStringLiteral("Yatırım tutarı girilmemiş: Varsayımlar bölümünden girin"));
    }
}

} // namespace apppulse::ui
