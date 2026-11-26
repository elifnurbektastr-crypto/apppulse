#include "ui/OverviewPage.h"

#include "application/DisplayNames.h"
#include "ui/AreaTrendChart.h"
#include "ui/DonutChart.h"
#include "ui/RankedBarChart.h"
#include "ui/Sparkline.h"
#include "ui/Theme.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <cmath>
#include <vector>

namespace apppulse::ui {

using namespace apppulse::application;
using namespace apppulse::domain;

// -----------------------------------------------------------------------------
// KpiCard: simge, başlık, büyük değer, küçük eğilim çizgisi, renkli değişim etiketi.
// -----------------------------------------------------------------------------
class KpiCard : public QFrame {
public:
    KpiCard(const QString& glyph, const QColor& color, const QColor& soft, const QString& title)
        : color_(color)
    {
        setObjectName(QStringLiteral("card"));
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 14, 18, 14);
        layout->setSpacing(6);
        auto* header = new QHBoxLayout;
        header->addWidget(createIconBadge(glyph, color, soft));
        title_ = new QLabel(title);
        title_->setObjectName(QStringLiteral("kpiTitle"));
        header->addWidget(title_);
        header->addStretch();
        layout->addLayout(header);
        auto* middle = new QHBoxLayout;
        value_ = new QLabel(QStringLiteral("—"));
        value_->setObjectName(QStringLiteral("kpiValue"));
        middle->addWidget(value_);
        middle->addStretch();
        spark_ = new Sparkline;
        middle->addWidget(spark_, 0, Qt::AlignBottom);
        layout->addLayout(middle);
        footer_ = new QHBoxLayout;
        chip_ = createChip(QString(), theme::kMuted, theme::kTrack);
        footer_->addWidget(chip_);
        caption_ = new QLabel;
        caption_->setObjectName(QStringLiteral("muted"));
        footer_->addWidget(caption_);
        footer_->addStretch();
        layout->addLayout(footer_);
    }

    // Tampon 20a: Kartın altına "Nasıl hesaplandı?" bağlantısı; tıklanınca verilen işlev çalışır.
    void addExplainLink(std::function<void()> onClick)
    {
        auto* link = new QLabel(QStringLiteral("<a href='#' style='color:%1; text-decoration:none'>Nasıl hesaplandı?</a>")
                                    .arg(theme::kAccent.name()));
        link->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
        QObject::connect(link, &QLabel::linkActivated, link, [onClick](const QString&) { onClick(); });
        footer_->addWidget(link);
    }

    void setValue(const QString& value, const QString& tooltip)
    {
        value_->setText(value);
        setToolTip(tooltip);
    }
    void setSpark(std::vector<double> values) { spark_->setValues(std::move(values), color_); }
    void setChipText(const QString& text, const QColor& fg, const QColor& bg, const QString& caption)
    {
        setChip(chip_, text, fg, bg);
        caption_->setText(caption);
    }

private:
    QColor color_;
    QLabel* title_ = nullptr;
    QLabel* value_ = nullptr;
    Sparkline* spark_ = nullptr;
    QLabel* chip_ = nullptr;
    QLabel* caption_ = nullptr;
    QHBoxLayout* footer_ = nullptr;
};

namespace {

QColor rootCauseColor(RootCause cause)
{
    switch (cause) {
    case RootCause::TeknikHata:          return theme::kAccent;
    case RootCause::KullanimZorlugu:     return theme::kTeal;
    case RootCause::EgitimEksigi:        return theme::kAmber;
    case RootCause::SurecUyumsuzlugu:    return theme::kBlue;
    }
    return theme::kGray;
}

// "▲ %12": artış/azalış etiketi. lowerIsBetter: kayıp düşerse iyi (yeşil).
void showDelta(KpiCard* card, double current, std::optional<double> previous, const QString& caption)
{
    if (!previous.has_value() || *previous <= 0.0) {
        card->setChipText(QString(), theme::kMuted, theme::kTrack, QString());
        return;
    }
    const double change = (current - *previous) / *previous;
    const bool up = change >= 0.0;
    const QString text = (up ? QStringLiteral("▲ ") : QStringLiteral("▼ ")) + formatPercent(std::abs(change));
    // Kayıp göstergesi: artış KÖTÜ (kırmızı), azalış İYİ (yeşil).
    card->setChipText(text, up ? theme::kBad : theme::kGood, up ? theme::kBadSoft : theme::kGoodSoft, caption);
}

// Düzenden (layout) bütün öğeleri siler: satırlar her gösterimde yeniden kurulur.
void clearLayout(QLayout* layout)
{
    while (QLayoutItem* item = layout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
}

} // namespace

OverviewPage::OverviewPage(QWidget* parent)
    : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    // --- 1. Kartlar ---------------------------------------------------------
    auto* kpis = new QHBoxLayout;
    kpis->setSpacing(16);
    annualLoss_ = new KpiCard(QStringLiteral(u""), theme::kAccent, theme::kAccentSoft,
                              QStringLiteral("Yıllık kayıp"));
    periodLoss_ = new KpiCard(QStringLiteral(u""), theme::kTeal, theme::kTealSoft,
                              QStringLiteral("Bu dönem kayıp"));
    netBenefit_ = new KpiCard(QStringLiteral(u""), theme::kGood, theme::kGoodSoft,
                              QStringLiteral("Önerilen düzeltmeler"));
    leakage_ = new KpiCard(QStringLiteral(u""), theme::kAmber, theme::kWarnSoft,
                           QStringLiteral("Yatırım sızıntısı"));
    annualLoss_->addExplainLink([this] {
        if (onExplainAnnualLoss_) {
            onExplainAnnualLoss_();
        }
    });
    cardWidgets_[QStringLiteral("yillik")] = annualLoss_;
    cardWidgets_[QStringLiteral("donem")] = periodLoss_;
    cardWidgets_[QStringLiteral("oneri")] = netBenefit_;
    cardWidgets_[QStringLiteral("sizinti")] = leakage_;
    for (KpiCard* card : {annualLoss_, periodLoss_, netBenefit_, leakage_}) {
        kpis->addWidget(card, 1);
    }
    root->addLayout(kpis);

    // --- 2. Eğilim | nedenler ------------------------------------------------
    auto* middle = new QHBoxLayout;
    middle->setSpacing(16);
    Card trend = createCard(QStringLiteral("Haftalık kayıp"),
                            QStringLiteral("Son 8 haftanın güven ağırlıklı kaybı (TL, hafta başına). En sağdaki "
                                           "nokta dönemin son haftası. Haftaya fareyle gelince ayrıntı."));
    trendChart_ = new AreaTrendChart;
    trendChart_->setEmptyText(QStringLiteral("Eğilim için en az 2 haftalık veri gerekir"));
    trend.body->addWidget(trendChart_);
    middle->addWidget(trend.frame, 3);
    cardWidgets_[QStringLiteral("haftalik")] = trend.frame;
    Card causes = createCard(QStringLiteral("Kayıp neden oluşuyor?"),
                             QStringLiteral("Yıllık kaybın parçaları; yüzdeler TOPLAM kayba göre (Analiz → Kök neden "
                                            "\"Toplamdaki pay\" ile aynı). \"Belirsiz\": sorunu bilinmeyen kayıp; önce "
                                            "incelenmeli. \"Çözülmüş\": dönemde kayıp yaratmış, artık çözülmüş sorunlar.\n"
                                            "Kök neden çözüm türünü belirler: teknik hata → yazılım düzeltmesi, "
                                            "eğitim eksiği → eğitim, kullanım zorluğu → tasarım, süreç → süreç."));
    causes_ = new DonutChart;
    causes.body->addWidget(causes_);
    middle->addWidget(causes.frame, 2);
    cardWidgets_[QStringLiteral("neden")] = causes.frame;
    root->addLayout(middle, 3);

    // --- 3. Nerede? | veri güveni | ilk 3 karar --------------------------------
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(16);
    Card where = createCard(QStringLiteral("Nerede kaybediliyor?"),
                            QStringLiteral("Kaybın sistemdeki yeri: modül · ekran / iş türü (en çok kaybettiren 5 "
                                           "yer). Kişi bazında bilgi yoktur. Hepsi: soldaki menüde \"Nerede?\"."));
    places_ = new RankedBarChart;
    places_->setEmptyText(QStringLiteral("Kayıp yok"));
    where.body->addWidget(places_);
    bottom->addWidget(where.frame, 1);
    cardWidgets_[QStringLiteral("nerede")] = where.frame;

    Card trust = createCard(QStringLiteral("Veri güveni"),
                            QStringLiteral("Rakamlara ne kadar güvenilebilir?\n"
                                           "Ölçüme dayanan: kaybın doğrudan ölçülen kısmı (gerisi yedek tahmin).\n"
                                           "Güven ağırlığı: güven katsayılarıyla ağırlıklı TL ÷ ağırlıksız TL.\n"
                                           "Nedeni bilinen: kaybın bir soruna atanmış kısmı."));
    auto* meters = new QGridLayout;
    meters->setVerticalSpacing(14);
    meters->setHorizontalSpacing(12);
    measured_ = addMeter(meters, 0, QStringLiteral("Ölçüme dayanan"),
                         QStringLiteral("Kaybın doğrudan süre ölçümüne dayanan payı"));
    weighted_ = addMeter(meters, 1, QStringLiteral("Güven ağırlığı"),
                         QStringLiteral("Güven ağırlıklı TL ÷ ağırlıksız TL"));
    classified_ = addMeter(meters, 2, QStringLiteral("Nedeni bilinen"),
                           QStringLiteral("Sorunlara atanmış kayıp ÷ toplam kayıp"));
    trust.body->addLayout(meters);
    trust.body->addStretch();
    bottom->addWidget(trust.frame, 1);
    cardWidgets_[QStringLiteral("guven")] = trust.frame;

    Card decisions = createCard(QStringLiteral("İlk 3 karar"),
                                QStringLiteral("Öncelik sırasına göre ilk 3 sorun ve ilk yıl net faydası.\n"
                                               "● yeşil: her senaryoda kârlı · ● turuncu: varsayıma bağlı · "
                                               "● gri: kârlı değil / yalnızca iyimser senaryoda.\n"
                                               "Hepsi ve ayrıntı: soldaki menüde \"Kararlar\"."));
    decisions_ = new QGridLayout;
    decisions_->setVerticalSpacing(12);
    decisions_->setColumnStretch(1, 1);
    decisions.body->addLayout(decisions_);
    decisions.body->addStretch();
    bottom->addWidget(decisions.frame, 1);
    cardWidgets_[QStringLiteral("karar")] = decisions.frame;
    root->addLayout(bottom, 2);
}

std::vector<std::pair<QString, QString>> OverviewPage::cardTitles()
{
    return {
        {QStringLiteral("yillik"), QStringLiteral("Yıllık kayıp")},
        {QStringLiteral("donem"), QStringLiteral("Bu dönem kayıp")},
        {QStringLiteral("oneri"), QStringLiteral("Önerilen düzeltmeler")},
        {QStringLiteral("sizinti"), QStringLiteral("Yatırım sızıntısı")},
        {QStringLiteral("haftalik"), QStringLiteral("Haftalık kayıp")},
        {QStringLiteral("neden"), QStringLiteral("Kayıp neden oluşuyor?")},
        {QStringLiteral("nerede"), QStringLiteral("Nerede kaybediliyor?")},
        {QStringLiteral("guven"), QStringLiteral("Veri güveni")},
        {QStringLiteral("karar"), QStringLiteral("İlk 3 karar")},
    };
}

void OverviewPage::setHiddenCards(const QStringList& ids)
{
    for (const auto& [id, widget] : cardWidgets_) {
        widget->setVisible(!ids.contains(id));
    }
}

OverviewPage::Meter OverviewPage::addMeter(QGridLayout* grid, int row, const QString& label, const QString& tooltip)
{
    auto* name = new QLabel(label);
    name->setToolTip(tooltip);
    Meter meter;
    meter.bar = new QProgressBar;
    meter.bar->setRange(0, 1000);
    meter.bar->setTextVisible(false);
    meter.value = new QLabel(QStringLiteral("—"));
    meter.value->setStyleSheet(QStringLiteral("font-weight: 600;"));
    meter.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    meter.value->setMinimumWidth(42);
    grid->addWidget(name, row, 0);
    grid->addWidget(meter.bar, row, 1);
    grid->addWidget(meter.value, row, 2);
    grid->setColumnStretch(1, 1);
    return meter;
}

void OverviewPage::setMeter(const Meter& meter, std::optional<double> ratio)
{
    const double value = std::clamp(ratio.value_or(0.0), 0.0, 1.0);
    meter.bar->setValue(static_cast<int>(std::lround(value * 1000.0)));
    // Renk değere göre: düşük güven turuncu, yüksek mor (rakam tek başına okunmasın diye).
    const QColor color = !ratio.has_value() ? theme::kGray : (value < 0.6 ? theme::kAmber : theme::kAccent);
    meter.bar->setStyleSheet(QStringLiteral("QProgressBar::chunk { background: %1; border-radius: 4px; }")
                                 .arg(color.name()));
    meter.value->setText(formatPercent(ratio));
}

void OverviewPage::setTrend(const DashboardTrend& trend, const QString& comparisonCaption)
{
    trend_ = trend;
    comparisonCaption_ = comparisonCaption;
}

void OverviewPage::showData(const DashboardData& dashboard)
{
    // --- Kartlar --------------------------------------------------------------
    std::vector<double> weeklyTl;
    std::vector<double> weeklyHours;
    std::vector<AreaTrendChart::Point> points;
    if (trend_) {
        // Verinin başlamasından önceki boş haftalar gösterilmez (eğri sıfırdan "yükselmiş" görünmesin).
        auto first = std::find_if(trend_->weeks.begin(), trend_->weeks.end(),
                                  [](const TrendWeek& w) { return w.attemptCount > 0; });
        for (auto it = first; it != trend_->weeks.end(); ++it) {
            weeklyTl.push_back(it->weightedLossTl);
            weeklyHours.push_back(it->lostHours);
            const QString day = formatDate(it->start).left(5);   // "09.11"
            points.push_back({day, it->weightedLossTl,
                              QStringLiteral("%1 haftası\nKayıp: %2 (ağırlıklı)\n%3 saat · %4 iş")
                                  .arg(formatDate(it->start), formatTl(it->weightedLossTl),
                                       formatNumber(it->lostHours, 1), QString::number(it->attemptCount))});
        }
    }

    QString volumeTip;
    for (const ModuleVolume& m : dashboard.volumes) {
        volumeTip += QStringLiteral("\n%1: %2 iş/yıl (%3)")
                         .arg(toQString(m.moduleName), formatNumber(m.volume.annualAttempts, 0),
                              toQString(volumeSourceText(m.volume)));
        if (m.volume.seasonalityWarning && m.volume.intensityRatio) {
            volumeTip += QStringLiteral(" — dönem tipik olmayabilir (%1 kat)")
                             .arg(formatNumber(*m.volume.intensityRatio, 2));
        }
    }
    annualLoss_->setValue(formatTl(dashboard.annualizedWeightedLossTl),
                          QStringLiteral("Güven ağırlıklı yıllık kayıp = dönem kaybı × (yıllık iş ÷ dönemdeki iş).\n"
                                         "Senaryo aralığı: %1 – %2")
                                  .arg(formatTl(dashboard.annualLossRangeTl.pessimistic),
                                       formatTl(dashboard.annualLossRangeTl.optimistic))
                              + volumeTip);
    annualLoss_->setSpark(weeklyTl);
    showDelta(annualLoss_, dashboard.annualizedWeightedLossTl,
              trend_ ? trend_->previousAnnualLossTl : std::nullopt, comparisonCaption_);

    periodLoss_->setValue(formatNumber(dashboard.periodLostHours, 1) + QStringLiteral(" saat"),
                          QStringLiteral("Bu dönemde kaybedilen süre (ölçülen + tahmini)."));
    periodLoss_->setSpark(weeklyHours);
    showDelta(periodLoss_, dashboard.periodLostHours, trend_ ? trend_->previousLostHours : std::nullopt,
              comparisonCaption_);

    double benefit = 0.0;
    int recommended = 0;
    for (const DashboardRow& row : dashboard.priorities) {
        if (row.item.recommended) {
            benefit += row.netBenefitTl.expected;
            ++recommended;
        }
    }
    netBenefit_->setValue(recommended > 0 ? QStringLiteral("+") + formatTl(benefit) : QStringLiteral("—"),
                          QStringLiteral("Önerilen düzeltmelerin ilk yıl net faydası toplamı "
                                         "(yıllık tasarruf − çözüm maliyeti)."));
    netBenefit_->setChipText(recommended > 0 ? QStringLiteral("%1 öneri").arg(recommended) : QStringLiteral("öneri yok"),
                             recommended > 0 ? theme::kAccent : theme::kMuted,
                             recommended > 0 ? theme::kAccentSoft : theme::kTrack,
                             QStringLiteral("%1 sorundan").arg(dashboard.priorities.size()));

    if (dashboard.leakage) {
        leakage_->setValue(formatPercent(dashboard.leakage->expected, 1),
                           QStringLiteral("Yıllık kayıp ÷ yatırım tutarı (%1). Aralık %2 – %3.%4")
                               .arg(formatTl(*dashboard.investmentTl), formatPercent(dashboard.leakage->pessimistic, 1),
                                    formatPercent(dashboard.leakage->optimistic, 1),
                                    dashboard.leakageIsModuleContribution
                                        ? QStringLiteral("\nSeçili modülün katkısı.") : QString()));
        leakage_->setChipText(QStringLiteral("yılda"), theme::kAmber, theme::kWarnSoft,
                              QStringLiteral("yatırımın boşa giden payı"));
    } else {
        leakage_->setValue(QStringLiteral("—"), QStringLiteral("Yatırım tutarı girilmemiş: Varsayımlar sayfasından girin."));
        leakage_->setChipText(QStringLiteral("yatırım girilmemiş"), theme::kMuted, theme::kTrack, QString());
    }

    // --- Eğilim ve nedenler -----------------------------------------------------
    trendChart_->setPoints(std::move(points));

    // Tampon 20a: Dilimler toplamın PARÇALARIDIR (kök nedenler + belirsiz + çözülmüş = yıllık kayıp; testli).
    // Lejanttaki pay toplama göre; ipucunda ayrıca "nedeni bilinende" pay (Analiz sayfasıyla aynı sayı).
    std::vector<DonutChart::Slice> slices;
    for (const RootCauseLoss& cause : dashboard.lossByRootCause) {
        slices.push_back({rootCauseLabel(cause.rootCause), cause.annualizedWeightedLossTl,
                          rootCauseColor(cause.rootCause),
                          QStringLiteral("%1: %2 / yıl\nNedeni bilinen kayıpta payı: %3\nÖnerilen aksiyon: %4")
                              .arg(rootCauseLabel(cause.rootCause), formatTl(cause.annualizedWeightedLossTl),
                                   formatPercent(cause.share), toQString(cause.action.title))});
    }
    slices.push_back({QStringLiteral("Belirsiz"), dashboard.unclassifiedAnnualizedLossTl, theme::kGray,
                      QStringLiteral("Sorunu bilinmeyen kayıp: %1 / yıl\nÖnce incelenip sınıflandırılmalı.")
                          .arg(formatTl(dashboard.unclassifiedAnnualizedLossTl))});
    slices.push_back({QStringLiteral("Çözülmüş sorunlar"), dashboard.resolvedAnnualizedLossTl, theme::kResolved,
                      QStringLiteral("Dönem içinde kayıp yaratmış ama artık çözülmüş sorunlar: %1 / yıl\n"
                                     "Karar gerektirmez; plana girmez.")
                          .arg(formatTl(dashboard.resolvedAnnualizedLossTl))});
    causes_->setSlices(std::move(slices), formatCompactTl(dashboard.annualizedWeightedLossTl),
                       currencySymbol() + QStringLiteral(" / yıl"));

    // --- Yerler -------------------------------------------------------------------
    std::vector<RankedBarChart::Bar> bars;
    for (const PlaceLoss& place : dashboard.lossByPlace) {
        if (bars.size() == 5 || place.annualizedWeightedLossTl <= 0.0) {
            break;
        }
        RankedBarChart::Bar bar;
        bar.label = toQString(place.moduleName) + QStringLiteral(" · ") + toQString(place.taskType);
        bar.value = place.annualizedWeightedLossTl;
        bar.valueText = formatPercent(place.share);
        bar.tooltip = QStringLiteral("%1\n%2 / yıl · %3 iş").arg(bar.label, formatTl(place.annualizedWeightedLossTl),
                                                                  QString::number(place.attemptCount));
        bars.push_back(std::move(bar));
    }
    places_->setBars(std::move(bars));

    // --- Veri güveni -------------------------------------------------------------------
    setMeter(measured_, dashboard.measuredShare);
    setMeter(weighted_, dashboard.weightedToRawRatio);
    setMeter(classified_, dashboard.annualizedWeightedLossTl > 0.0
                              ? std::optional<double>(1.0 - dashboard.unclassifiedAnnualizedLossTl
                                                                / dashboard.annualizedWeightedLossTl)
                              : std::nullopt);

    // --- İlk 3 karar -------------------------------------------------------------------
    clearLayout(decisions_);
    int row = 0;
    for (const DashboardRow& item : dashboard.priorities) {
        if (row == 3) {
            break;
        }
        auto* dot = new QLabel(QStringLiteral("●"));
        dot->setStyleSheet(QStringLiteral("color: %1; font-size: 16px;").arg(robustnessColor(item.robustness).name()));
        auto* title = new QLabel((QStringLiteral("<b>%1</b><br><span style='color:") + theme::kMuted.name()
                                 + QStringLiteral(";font-size:11px'>%2 · %3</span>"))
                                     .arg(toQString(item.item.title).toHtmlEscaped(),
                                          toQString(item.moduleName).toHtmlEscaped(),
                                          toQString(robustnessLabel(item.robustness)).toHtmlEscaped()
                                              // Tampon 21d: veri yeterli değilse gözlem sayısı da görünsün.
                                              + (evidenceFor(item).level == EvidenceLevel::Sufficient
                                                     ? QString()
                                                     : QStringLiteral(" · %1 gözlem").arg(evidenceFor(item).observations))));
        const double net = item.netBenefitTl.expected;
        auto* value = new QLabel((net >= 0.0 ? QStringLiteral("+") : QString()) + formatCompactTl(net));
        value->setStyleSheet(QStringLiteral("font-weight: 700; color: %1;")
                                 .arg((net >= 0.0 ? theme::kGood : theme::kBad).name()));
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        const QString tip = QStringLiteral("%1\nNet fayda (ilk yıl): %2\nAralık: %3 … %4\nÖnerilen aksiyon: %5")
                                .arg(toQString(item.item.title), formatTl(net), formatTl(item.netBenefitTl.pessimistic),
                                     formatTl(item.netBenefitTl.optimistic), toQString(item.item.action.title));
        for (QLabel* label : {dot, title, value}) {
            label->setToolTip(tip);
        }
        decisions_->addWidget(dot, row, 0, Qt::AlignTop);
        decisions_->addWidget(title, row, 1);
        decisions_->addWidget(value, row, 2);
        ++row;
    }
    if (row == 0) {
        auto* none = new QLabel(QStringLiteral("Açık sorun yok"));
        none->setObjectName(QStringLiteral("muted"));
        decisions_->addWidget(none, 0, 0, 1, 3);
    }
}

} // namespace apppulse::ui
