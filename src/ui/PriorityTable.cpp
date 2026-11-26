#include "ui/PriorityTable.h"

#include "ui/Theme.h"
#include "application/DisplayNames.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QComboBox>
#include <QFont>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QLabel>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

namespace apppulse::ui {

using namespace apppulse::application;
using namespace apppulse::domain;

namespace {

// Öncelik tablosu sütunları (sıra = ekrandaki sıra)
enum PriorityColumn {
    ColRank, ColStatus, ColModule, ColIssue, ColRootCause, ColAction, ColOwner, ColAnnualLoss,
    ColRatio, ColSavings, ColCost, ColNetBenefit, ColRange, ColRobustness, ColPayback, ColWarning,
    PriorityColumnCount
};

} // namespace (anonim)

PriorityTable::PriorityTable(QWidget* parent)
    : QGroupBox(QStringLiteral("Öncelik listesi"), parent)
{
    auto* layout = new QVBoxLayout(this);
    table_ = createTable({QStringLiteral("#"), QStringLiteral("Durum"), QStringLiteral("Modül"),
                          QStringLiteral("Sorun"), QStringLiteral("Kök neden (değiştirilebilir)"),
                          QStringLiteral("Önerilen aksiyon"), QStringLiteral("Sorumlu"),
                          QStringLiteral("Yıllık kayıp"), QStringLiteral("Oran"),
                          QStringLiteral("Yıllık tasarruf"), QStringLiteral("Çözüm maliyeti"),
                          QStringLiteral("Net fayda"), QStringLiteral("Senaryo aralığı"),
                          QStringLiteral("Sağlamlık"), QStringLiteral("Geri ödeme"),
                          QStringLiteral("Uyarı")});
    table_->horizontalHeaderItem(ColPayback)->setToolTip(
        QStringLiteral("Çözüm maliyeti / aylık tasarruf (beklenen senaryo). Yaklaşık: paranın zaman "
                       "değeri hesaba katılmaz. Senaryo aralığı için hücrenin üzerine gelin."));
    // Kısa başlık + açıklama ipucu: Sütun sayısı arttıkça uzun başlıklar asıl bilgiyi
    // (sorun adı) sıkıştırıyordu.
    table_->horizontalHeaderItem(ColNetBenefit)->setToolTip(
        QStringLiteral("Beklenen senaryoda ilk yıl net fayda = yıllık kayıp × oran − çözüm maliyeti"));
    table_->horizontalHeaderItem(ColRange)->setToolTip(
        QStringLiteral("Kötümser … iyimser senaryoda net fayda (ayrıntı için hücrenin üzerine gelin)"));
    table_->horizontalHeaderItem(ColRobustness)->setToolTip(
        QStringLiteral("Sağlam: her senaryoda kârlı · Varsayıma bağlı: kötümserde zarar · "
                       "Yalnızca iyimserde kârlı · Kârlı değil"));
    // Tampon 10 (karar 3): Başlığa tıklamak sıralamayı DEĞİŞTİRMEZ (sıralamayı "Sırala" kutusu
    // yapar); tıklama kapalı.
    table_->horizontalHeader()->setSectionsClickable(false);
    // Tampon 21a: Maliyet ve oran düzeltilebilir (çift tıkla). Rakamı bilen kişi girer; net fayda,
    // sağlamlık ve bütçe planı bunlara dayanır. Diğer hücreler salt okunur (showData'da).
    table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    table_->horizontalHeaderItem(ColCost)->setText(QStringLiteral("Çözüm maliyeti ✎"));
    table_->horizontalHeaderItem(ColCost)->setToolTip(
        QStringLiteral("Tek seferlik çözüm maliyeti (TL). Çift tıklayıp düzeltin: bütün rakamlar yeniden hesaplanır."));
    table_->horizontalHeaderItem(ColRatio)->setText(QStringLiteral("Oran ✎"));
    table_->horizontalHeaderItem(ColRatio)->setToolTip(
        QStringLiteral("Giderilebilir oran: düzeltme kaybın ne kadarını kaldırır (0–1 ya da %). Çift tıklayıp "
                       "düzeltin. Senaryolar: kötümser/iyimser = bu değer ∓ 0,2."));
    connect(table_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (filling_ || (item->column() != ColCost && item->column() != ColRatio)) {
            return;
        }
        const std::int64_t issueId = table_->item(item->row(), ColRank)->data(Qt::UserRole).toLongLong();
        QString text = item->text().trimmed();
        text.remove(currencySymbol()).remove(QStringLiteral("TL")).remove(QLatin1Char('%')).remove(QStringLiteral("✎"));
        const bool percent = item->text().contains(QLatin1Char('%'));
        bool ok = false;
        const std::optional<double> value = parseAmount(text.trimmed(), ok);
        if (!ok || !value) {
            emit editRejected(QStringLiteral("\"%1\" bir sayı değil.").arg(item->text()));
            return;
        }
        if (item->column() == ColCost) {
            emit economicsChanged(issueId, *value, std::nullopt);
        } else {
            // "60" ya da "%60" yazılırsa yüzde kabul edilir; "0,6" oran.
            const double ratio = percent || *value > 1.0 ? *value / 100.0 : *value;
            emit economicsChanged(issueId, std::nullopt, ratio);
        }
    });
    layout->addWidget(table_);
    // Tampon 19b: Daha az sütun. Sorumlu, yıllık tasarruf ve senaryo aralığı gizli; bilgileri ilgili
    // hücrelerin ipucunda (aksiyon / net fayda) ve CSV dışa aktarmada duruyor.
    for (const int hidden : {ColOwner, ColSavings, ColRange}) {
        table_->setColumnHidden(hidden, true);
    }
    auto* formula = createNote(QStringLiteral(
        "Net fayda = yıllık kayıp × giderilebilir oran − çözüm maliyeti. "
        "En pahalı sorun en öncelikli olmayabilir: ucuz ve etkili çözümler öne çıkar. "
        "Kök neden önceliği değil, önerilen aksiyonu belirler.\n"
        "Senaryolar: güven katsayıları ± delta ve oran düşük/yüksek. Kötümser, ikisinin birlikte kötü "
        "gittiği durumdur: bir olasılık değil, kötü durum sınırıdır."));
    layout->addWidget(formula);
}

void PriorityTable::updateSortIndicator(PriorityOrder order)
{
    // Neden Qt'nin kendi sıralama işareti (setSortIndicator) değil? O, ok için BÜTÜN sütun
    // başlıklarında yer ayırıyor; tablo genişleyip sağdaki sütunlar ekrandan taşıyordu.
    // Ok yalnızca sıralanan sütunun başlık metnine eklenir.
    const bool byPayback = order == PriorityOrder::Payback;
    // Net fayda büyükten küçüğe (▼), geri ödeme kısadan uzuna (▲).
    table_->horizontalHeaderItem(ColNetBenefit)
        ->setText(byPayback ? QStringLiteral("Net fayda") : QStringLiteral("Net fayda ▼"));
    table_->horizontalHeaderItem(ColPayback)
        ->setText(byPayback ? QStringLiteral("Geri ödeme ▲") : QStringLiteral("Geri ödeme"));
}

void PriorityTable::showData(const DashboardData& dashboard)
{
    filling_ = true;   // Tampon 21a: doldururken itemChanged düzenleme sayılmaz
    table_->setRowCount(static_cast<int>(dashboard.priorities.size()));
    for (int row = 0; row < static_cast<int>(dashboard.priorities.size()); ++row) {
        const DashboardRow& r = dashboard.priorities[static_cast<std::size_t>(row)];
        const ImprovementRecommendation& item = r.item;

        // Tampon 13 (S2): Kayıp ayrıştırılamadıysa öneri bu rakama dayandığı için "(?)" ile işaretlenir.
        QString statusText = item.recommended ? QStringLiteral("ÖNERİLİR") : QStringLiteral("önerilmez");
        if (r.lossUnseparated) {
            statusText += QStringLiteral(" (?)");
        }
        auto* status = textItem(statusText);
        if (r.lossUnseparated) {
            status->setToolTip(unseparatedTooltip());
        }
        auto* rank = numberItem(QString::number(row + 1));
        rank->setData(Qt::UserRole, QVariant::fromValue<qlonglong>(item.issueId));   // düzenlemede hangi sorun
        table_->setItem(row, ColRank, rank);
        table_->setItem(row, ColStatus, status);
        table_->setItem(row, ColModule, textItem(toQString(r.moduleName)));
        table_->setItem(row, ColIssue, textItem(toQString(item.title)));
        table_->setItem(row, ColRootCause, textItem(rootCauseLabel(item.rootCause)));

        // Kök neden: hücrenin üstüne seçim kutusu (İş birimi 2, karar 4). Altta duran
        // metin öğesi renk/sıralama için kalır; kullanıcı kutuyu görür.
        auto* causeBox = new QComboBox;   // sahibi tablo olur (setCellWidget)
        for (RootCause cause : kAllRootCauses) {
            causeBox->addItem(rootCauseLabel(cause), static_cast<int>(cause));
        }
        causeBox->setCurrentIndex(causeBox->findData(static_cast<int>(item.rootCause)));
        // Bağlantıyı mevcut değer AYARLANDIKTAN SONRA kuruyoruz; aksi halde ilk
        // ayarlamanın kendisi "değişti" sinyali üretip gereksiz kayıt yapardı.
        const std::int64_t issueId = item.issueId;
        connect(causeBox, &QComboBox::currentIndexChanged, this, [this, causeBox, issueId](int) {
            emit rootCauseChanged(issueId, static_cast<RootCause>(causeBox->currentData().toInt()));
        });
        table_->setCellWidget(row, ColRootCause, causeBox);

        auto* action = textItem(toQString(item.action.title));
        action->setToolTip(toQString(item.action.description) + QStringLiteral("\nSorumlu: ")
                           + toQString(item.action.owner));   // ayrıntı: fareyle üzerine gelince
        table_->setItem(row, ColAction, action);
        table_->setItem(row, ColOwner, textItem(toQString(item.action.owner)));
        table_->setItem(row, ColAnnualLoss, numberItem(formatTl(item.annualizedWeightedLossTl)));
        table_->setItem(row, ColRatio, numberItem(formatNumber(item.remediableRatio, 2)));
        table_->setItem(row, ColSavings, numberItem(formatTl(item.expectedAnnualSavingsTl)));
        table_->setItem(row, ColCost, numberItem(formatTl(item.solutionCostTl)));
        auto* net = numberItem(formatTl(item.score));
        net->setToolTip(QStringLiteral("%1 × %2 − %3 = %4\nYıllık tasarruf: %5\n"
                                       "Senaryo aralığı: %6 … %7")
                            .arg(formatTl(item.annualizedWeightedLossTl), formatNumber(item.remediableRatio, 2),
                                 formatTl(item.solutionCostTl), formatTl(item.score),
                                 formatTl(item.expectedAnnualSavingsTl), formatTl(r.netBenefitTl.pessimistic),
                                 formatTl(r.netBenefitTl.optimistic)));
        table_->setItem(row, ColNetBenefit, net);

        // İş birimi 3: senaryo aralığı ve sağlamlık
        auto* range = numberItem(formatTl(r.netBenefitTl.pessimistic) + QStringLiteral(" … ")
                                 + formatTl(r.netBenefitTl.optimistic));
        range->setToolTip(QStringLiteral("Kötümser: ") + formatTl(r.netBenefitTl.pessimistic)
                          + QStringLiteral("\nBeklenen: ") + formatTl(r.netBenefitTl.expected)
                          + QStringLiteral("\nİyimser: ") + formatTl(r.netBenefitTl.optimistic)
                          + QStringLiteral("\n(yıllık kayıp ") + formatTl(r.annualLossTl.pessimistic)
                          + QStringLiteral(" – ") + formatTl(r.annualLossTl.optimistic) + ')');
        table_->setItem(row, ColRange, range);
        auto* robustness = textItem(QStringLiteral("● ") + toQString(robustnessLabel(r.robustness)));
        // Tampon 21d: kararın dayandığı gözlem sayısı (sağlamlık senaryolara, bu ise veri miktarına bakar).
        const Evidence evidence = evidenceFor(r);
        robustness->setToolTip(range->toolTip() + QStringLiteral("\nDayandığı veri: %1 gözlem (%2)")
                                                      .arg(evidence.observations)
                                                      .arg(evidence.level == EvidenceLevel::Sufficient ? QStringLiteral("yeterli")
                                                           : evidence.level == EvidenceLevel::Limited  ? QStringLiteral("sınırlı")
                                                                                                       : QStringLiteral("yetersiz")));
        table_->setItem(row, ColRobustness, robustness);

        // İş birimi 4: geri ödeme (beklenen) + senaryo aralığı ipucu
        auto* payback = numberItem(formatPayback(item.payback));
        payback->setToolTip(QStringLiteral("Kötümser: ") + formatPayback(r.payback.pessimistic)
                            + QStringLiteral("\nBeklenen: ") + formatPayback(r.payback.expected)
                            + QStringLiteral("\nİyimser: ") + formatPayback(r.payback.optimistic));
        table_->setItem(row, ColPayback, payback);

        // Uyarı metni Qt'siz tek yerden (rowWarningText): CSV ile aynı.
        auto* warning = textItem(toQString(rowWarningText(r)));
        QStringList warningTips;
        if (item.solutionCostMissing) {
            warningTips << QStringLiteral("Çözüm maliyeti 0: 'ücretsiz' mi yoksa 'henüz girilmedi' mi "
                                          "ayırt edilemez. Bu satır yapay olarak üst sıralara çıkabilir.");
        }
        if (r.lossUnseparated) {
            warningTips << unseparatedTooltip();
        }
        if (r.comparativeAdjustmentAnnualTl > 0.0) {
            warningTips << adjustedTooltip();
        }
        warning->setToolTip(warningTips.join(QStringLiteral("\n\n")));
        table_->setItem(row, ColWarning, warning);

        // Görsel ayrım: öneriler yeşil-kalın, önerilmeyenler gri.
        QFont font = status->font();
        font.setBold(item.recommended);
        status->setFont(font);
        const QColor color = item.recommended ? theme::kGood : theme::kMuted;
        for (int col = 0; col < PriorityColumnCount; ++col) {
            if (col == ColStatus || !item.recommended) {
                table_->item(row, col)->setForeground(color);
            }
        }
        robustness->setForeground(robustnessColor(r.robustness));
        QFont robustnessFont = robustness->font();
        robustnessFont.setBold(r.robustness == Robustness::Robust);
        robustness->setFont(robustnessFont);
    }
    // Tampon 21a: Yalnızca maliyet ve oran düzenlenebilir; diğer hücreler salt okunur.
    for (int r = 0; r < table_->rowCount(); ++r) {
        for (int c = 0; c < PriorityColumnCount; ++c) {
            if (QTableWidgetItem* cell = table_->item(r, c)) {
                const bool editable = c == ColCost || c == ColRatio;
                cell->setFlags(editable ? (cell->flags() | Qt::ItemIsEditable) : (cell->flags() & ~Qt::ItemIsEditable));
            }
        }
    }
    filling_ = false;
    // Tüm sütunlar içeriğine göre (sorun adı kesilmesin); kalan boşluğu son sütun alsın.
    updateSortIndicator(dashboard.order);   // Tampon 10: hangi sütuna göre sıralı (genişlikten önce)
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setStretchLastSection(true);
}

} // namespace apppulse::ui
