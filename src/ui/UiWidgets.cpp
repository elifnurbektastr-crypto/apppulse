#include "ui/UiWidgets.h"

#include "ui/Theme.h"
#include <QAbstractItemView>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QScrollBar>
#include <QTableWidget>
#include <QVBoxLayout>

namespace apppulse::ui {

using namespace apppulse::application;

QTableWidgetItem* textItem(const QString& text)
{
    return new QTableWidgetItem(text);   // sahipliği tabloya geçer (setItem ile)
}

QTableWidgetItem* numberItem(const QString& text)
{
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return item;
}

QTableWidget* createTable(const QStringList& headers)
{
    auto* table = new QTableWidget;
    table->setColumnCount(static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);   // salt okunur
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->verticalHeader()->setVisible(false);
    table->setAlternatingRowColors(true);
    return table;
}

void fitTableHeight(QTableWidget* table, int minRows)
{
    int height = table->horizontalHeader()->sizeHint().height();
    for (int row = 0; row < table->rowCount(); ++row) {
        height += table->rowHeight(row);
    }
    if (table->rowCount() < minRows) {
        height += (minRows - table->rowCount()) * table->verticalHeader()->defaultSectionSize();
    }
    // Kenarlık + yatay kaydırma çubuğu (geniş tablolarda görünür; yer ayrılmazsa son satırı örter).
    height += 2 * table->frameWidth() + table->horizontalScrollBar()->sizeHint().height() + 2;
    table->setFixedHeight(height);
}

QLabel* createNote(const QString& text)
{
    // Tampon 19b: Açıklama ekranda paragraf olarak DURMAZ ("hiçbir yönetici bu kadar yazı okumaz");
    // kısa bir "ⓘ Nasıl okunur?" satırı kalır, metnin tamamı ipucunda.
    auto* note = new QLabel(QStringLiteral("ⓘ  Nasıl okunur?"));
    note->setToolTip(text);
    note->setCursor(Qt::WhatsThisCursor);
    note->setStyleSheet(mutedStyle());
    return note;
}

QColor robustnessColor(Robustness robustness)
{
    switch (robustness) {
    case Robustness::Robust:              return theme::kGood;            // tema: iyi (yeşil)
    case Robustness::AssumptionDependent: return theme::kAmber.darker(110);   // turuncu
    case Robustness::OptimisticOnly:
    case Robustness::NotProfitable:       return theme::kMuted;           // gri
    }
    return theme::kMuted;
}

QString unseparatedTooltip()
{
    return QStringLiteral(
        "Bu sorun çoğunlukla başka bir sorunla AYNI denemede görülüyor. Tek başına görüldüğü deneme "
        "sayısı (en az 5) yetmediği için hangisinin ne kadar yavaşlattığı ayrılamadı; kayıp eşit "
        "bölündü. Yıllık kayıp ve öneri güvenilmez olabilir: Sorunlar ayrı ayrı gözlenene kadar "
        "kararı rakama değil incelemeye dayandırın.");
}

QString adjustedTooltip()
{
    return QStringLiteral(
        "Hatalı denemelerin çoğu yavaşlık eşiğinin altında kaldığı için ölçülen kayıp eksikti: "
        "Karşılaştırmalı kontrol \"atama düşük\" dedi. Fark (hatalı − hatasız medyan × hatalı deneme "
        "sayısı, eksi ölçülen) TAHMİN olarak eklendi; ölçülen kayıp silinmedi. Kontrolün etiketi ve oranı "
        "düzeltme öncesi hâliyle gösterilir. Bu sorun için kontrol artık bağımsız bir doğrulama değil.");
}

} // namespace apppulse::ui
