#include "ui/EscapeTab.h"

#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include <vector>

namespace apppulse::ui {

using namespace apppulse::application;

EscapeTab::EscapeTab(const EscapeCheckService& escapes, QWidget* parent)
    : QWidget(parent)
    , escapes_(escapes)
{
    auto* layout = new QVBoxLayout(this);
    table_ = createTable({QStringLiteral("Modül"), QStringLiteral("İş türü"), QStringLiteral("Cevap bekleyen"),
                          QStringLiteral("Evet"), QStringLiteral("Hayır"), QStringLiteral("Kullanılan araçlar"),
                          QStringLiteral("Sistem dışında ort. süre")});
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    layout->addWidget(table_, 1);
    layout->addWidget(createNote(QStringLiteral(
        "Ajan kullanılmıyorsa sistem, çalışanın başka araca geçtiğini göremez; hata sonrası terk edilen ya da beklenenin 2 katından uzun "
        "süren işleri işaretler ve çalışana kendi ekranında \"Bu işi başka yolla mı yaptın?\" diye sorar. "
        "Teyit edilmemiş şüphe düşük güvenle (0,30) hesaba girer. Bu tablo kimlik içermez (KVKK); 3'ten az \"evet\" "
        "olan iş türünde araç ve süre gizlenir ki tek kişinin cevabı geri çıkarılamasın. "
        "Çalışan tarafını denemek için: Dosya → Çalışan ekranı (simülasyon).")));
}

void EscapeTab::showData(const DashboardData& dashboard)
{
    // Yalnızca TOPLU özet alınır: Bu sekme kimlikli şüphe listesine hiç dokunmaz.
    struct Row {
        QString module;
        EscapeSummary summary;
    };
    std::vector<Row> rows;
    int totalPending = 0;
    for (const ModuleVolume& module : dashboard.volumes) {   // seçili modüller, panel sırasıyla
        for (EscapeSummary& summary : escapes_.summarize(module.moduleId)) {
            totalPending += summary.pending;
            rows.push_back({toQString(module.moduleName), std::move(summary)});
        }
    }

    table_->setRowCount(static_cast<int>(rows.size()));
    for (int row = 0; row < static_cast<int>(rows.size()); ++row) {
        const Row& r = rows[static_cast<std::size_t>(row)];
        table_->setItem(row, 0, textItem(r.module));
        table_->setItem(row, 1, textItem(toQString(r.summary.taskType)));
        table_->setItem(row, 2, numberItem(QString::number(r.summary.pending)));
        table_->setItem(row, 3, numberItem(QString::number(r.summary.confirmed)));
        table_->setItem(row, 4, numberItem(QString::number(r.summary.denied)));

        QString tools;
        QString average;
        if (r.summary.confirmed == 0) {
            tools = QStringLiteral("—");   // kaçış teyit edilmedi: gizlenecek bir şey yok
            average = QStringLiteral("—");
        } else if (r.summary.detailsHidden) {
            tools = QStringLiteral("az teyit (gizlendi)");
            average = QStringLiteral("—");
        } else {
            for (const auto& [tool, count] : r.summary.tools) {
                tools += (tools.isEmpty() ? QString() : QStringLiteral(", ")) + toQString(tool) + QLatin1Char(' ')
                       + QString::number(count);
            }
            average = formatNumber(*r.summary.averageMinutes, 0) + QStringLiteral(" dk");
        }
        auto* toolItem = textItem(tools);
        if (r.summary.detailsHidden && r.summary.confirmed > 0) {
            toolItem->setToolTip(QStringLiteral("Küçük grup koruması: 3'ten az \"evet\" cevabı olan iş türünde araç ve "
                                                "süre gösterilmez; tek kişinin cevabı toplu rakamdan geri çıkarılamasın."));
        }
        table_->setItem(row, 5, toolItem);
        table_->setItem(row, 6, numberItem(average));
    }
    table_->resizeColumnsToContents();
    fitTableHeight(table_);   // Tampon 21b
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);

    emit pendingCountChanged(totalPending);   // sekme adı için (kimlik değil, yalnızca sayı)
}

} // namespace apppulse::ui
