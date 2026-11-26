#include "ui/UiWidgets.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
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

QLabel* createNote(const QString& text)
{
    auto* note = new QLabel(text);
    note->setWordWrap(true);
    note->setStyleSheet("color: #666; font-size: 11px;");
    return note;
}

QColor robustnessColor(Robustness robustness)
{
    switch (robustness) {
    case Robustness::Robust:              return QColor("#1f9d6b");   // tema: iyi (yeşil)
    case Robustness::AssumptionDependent: return QColor("#e08a12");   // turuncu
    case Robustness::OptimisticOnly:
    case Robustness::NotProfitable:       return QColor("#a3a7b8");   // gri
    }
    return QColor("#a3a7b8");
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
