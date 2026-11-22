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

CardLabels addCard(QHBoxLayout* row, const QString& title, const QString& note)
{
    auto* card = new QFrame;   // ebeveyni, layout'a eklenince pencere olur
    card->setFrameShape(QFrame::StyledPanel);
    card->setStyleSheet("QFrame { background: #f7f7f9; border: 1px solid #d8d8e0; border-radius: 6px; }"
                        "QLabel { border: none; }");
    auto* layout = new QVBoxLayout(card);

    auto* titleLabel = new QLabel(title);
    titleLabel->setStyleSheet("color: #555; font-size: 11px;");
    auto* value = new QLabel(QStringLiteral("—"));
    value->setStyleSheet("font-size: 20px; font-weight: bold; color: #1d2b4f;");
    auto* noteLabel = new QLabel(note);
    noteLabel->setStyleSheet("color: #888; font-size: 10px;");
    noteLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(value);
    layout->addWidget(noteLabel);
    row->addWidget(card);
    return {value, noteLabel};
}

QColor robustnessColor(Robustness robustness)
{
    switch (robustness) {
    case Robustness::Robust:              return QColor("#1e7b34");
    case Robustness::AssumptionDependent: return QColor("#c87500");
    case Robustness::OptimisticOnly:
    case Robustness::NotProfitable:       return QColor("#999999");
    }
    return QColor("#999999");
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
