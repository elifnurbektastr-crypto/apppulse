#include "ui/ManagerReport.h"

#include "ui/MainWindow.h"
#include "ui/Translate.h"
#include "ui/UiText.h"
#include "ui/UiWidgets.h"

#include <QDate>
#include <QFile>
#include <QFileInfo>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>

#include <algorithm>

namespace apppulse::ui {

using namespace apppulse::application;

namespace {

QString esc(const QString& text)
{
    return text.toHtmlEscaped();
}

QString row(const QStringList& cells, bool header = false)
{
    QString html = QStringLiteral("<tr>");
    for (const QString& cell : cells) {
        html += header ? QStringLiteral("<th>%1</th>").arg(esc(cell)) : QStringLiteral("<td>%1</td>").arg(esc(cell));
    }
    return html + QStringLiteral("</tr>");
}

} // namespace

QString managerReportHtml(const DashboardData& d, const DataIdentity& identity, const domain::Assumptions& assumptions)
{
    const LossBreakdown b = explainAnnualLoss(d, assumptions);
    double benefit = 0.0;
    int recommended = 0;
    for (const DashboardRow& r : d.priorities) {
        if (r.item.recommended) {
            benefit += r.netBenefitTl.expected;
            ++recommended;
        }
    }

    QString html = QStringLiteral(
        "<html><head><style>"
        "body { font-family: 'Segoe UI'; font-size: 9pt; color: #1c2033; }"
        "h1 { font-size: 16pt; margin: 0; } h2 { font-size: 11pt; margin: 14px 0 4px 0; color: #4b3fc0; }"
        ".muted { color: #6b7086; } .sim { color: #b45309; font-weight: bold; }"
        "table { border-collapse: collapse; width: 100%; } th { background: #eeecfd; text-align: left; }"
        "th, td { border: 1px solid #d9dbe6; padding: 3px 5px; } .big { font-size: 13pt; font-weight: bold; }"
        "</style></head><body>");
    html += QStringLiteral("<h1>%1</h1>").arg(esc(T("AppPulse — Yazılım yatırımı karar destek paneli")));
    html += QStringLiteral("<p class='muted'>%1 · %2 · %3: %4 – %5 · %6</p>")
                .arg(esc(identity.organizationName), esc(identity.applicationName), esc(T("Analiz dönemi")),
                     formatDate(identity.periodStart), formatDate(identity.periodEnd.plusMinutes(-1)),
                     esc(QDate::currentDate().toString(Qt::ISODate)));
    if (identity.simulated) {
        html += QStringLiteral("<p class='sim'>%1 — %2</p>")
                    .arg(esc(T("SİMÜLE VERİ")), esc(T("Bu rakamlar simülasyon verisinden; gerçek ölçüm değil (Bölüm 10).")));
    }

    // --- Ana rakamlar ---------------------------------------------------------------------
    html += QStringLiteral("<table><tr>");
    const auto metric = [&](const QString& title, const QString& value, const QString& note) {
        html += QStringLiteral("<td width='25%'><span class='muted'>%1</span><br><span class='big'>%2</span><br>"
                               "<span class='muted'>%3</span></td>")
                    .arg(esc(title), esc(value), esc(note));
    };
    metric(T("Yıllık kayıp"), formatTl(d.annualizedWeightedLossTl),
           T("aralık %1 … %2").arg(formatTl(d.annualLossRangeTl.pessimistic), formatTl(d.annualLossRangeTl.optimistic)));
    metric(T("Bu dönem kayıp"), formatNumber(d.periodLostHours, 1) + T(" saat"), QString());
    metric(T("Önerilen düzeltmeler"), recommended > 0 ? QStringLiteral("+") + formatTl(benefit) : QStringLiteral("—"),
           T("%1 öneri").arg(recommended));
    metric(T("Yatırım sızıntısı"), d.leakage ? formatPercent(d.leakage->expected, 1) : QStringLiteral("—"),
           d.leakage ? T("yatırımın boşa giden payı") : T("yatırım girilmemiş"));
    html += QStringLiteral("</tr></table>");

    // --- Hesap dökümü -------------------------------------------------------------------------
    html += QStringLiteral("<h2>%1</h2><p>").arg(esc(T("Yıllık kayıp nasıl hesaplandı?")));
    html += esc(QStringLiteral("%1 (%2) × %3 (%4) = %5 · × %6 (%7) = %8 · × %9 (%10) = %11")
                    .arg(T("Dönem kaybı"), formatNumber(b.lostMinutes / 60.0, 1) + T(" saat"),
                         T("Saatlik iş gücü maliyeti"), formatTl(b.hourlyCostTl), formatTl(b.rawTl),
                         T("Güven ağırlığı"), formatPercent(b.weightRatio), formatTl(b.weightedTl),
                         T("Yıllık hacim çarpanı"),
                         b.annualFactor ? QStringLiteral("×") + formatNumber(*b.annualFactor, 2) : QStringLiteral("—"),
                         formatTl(b.annualTl)));
    html += QStringLiteral("</p>");

    // --- Kararlar --------------------------------------------------------------------------------
    html += QStringLiteral("<h2>%1</h2><table>").arg(esc(T("Öncelik listesi")));
    html += row({QStringLiteral("#"), T("Sorun"), T("Modül"), T("Kök neden"), T("Önerilen aksiyon"), T("Çözüm maliyeti"),
                 T("Net fayda (ilk yıl)"), T("Sağlamlık"), T("Uyarı")},
                true);
    int rank = 0;
    for (const DashboardRow& r : d.priorities) {
        html += row({QString::number(++rank), toQString(r.item.title), toQString(r.moduleName),
                     rootCauseLabel(r.item.rootCause), trApp(r.item.action.title), formatTl(r.item.solutionCostTl),
                     formatTl(r.netBenefitTl.expected), trApp(robustnessLabel(r.robustness)), rowWarningTextUi(r)});
    }
    html += QStringLiteral("</table>");

    // --- Yerler ve nedenler (yan yana) ----------------------------------------------------------------
    html += QStringLiteral("<table><tr><td width='55%' style='border:none; vertical-align:top'>");
    html += QStringLiteral("<h2>%1</h2><table>").arg(esc(T("Nerede kaybediliyor?")));
    html += row({T("Modül"), T("Ekran / iş türü"), T("Yıllık kayıp"), T("Pay")}, true);
    const std::size_t places = std::min<std::size_t>(d.lossByPlace.size(), 6);
    for (std::size_t i = 0; i < places; ++i) {
        const PlaceLoss& p = d.lossByPlace[i];
        html += row({toQString(p.moduleName), toQString(p.taskType), formatTl(p.annualizedWeightedLossTl),
                     formatPercent(p.share)});
    }
    html += QStringLiteral("</table></td><td style='border:none; vertical-align:top'>");
    html += QStringLiteral("<h2>%1</h2><table>").arg(esc(T("Kayıp neden oluşuyor?")));
    html += row({T("Kök neden"), T("Yıllık kayıp"), T("Toplamdaki pay")}, true);
    const auto share = [&](double value) {
        return d.annualizedWeightedLossTl > 0.0 ? std::optional<double>(value / d.annualizedWeightedLossTl)
                                                : std::nullopt;
    };
    for (const RootCauseLoss& c : d.lossByRootCause) {
        html += row({rootCauseLabel(c.rootCause), formatTl(c.annualizedWeightedLossTl),
                     formatPercent(share(c.annualizedWeightedLossTl))});
    }
    html += row({T("Belirsiz"), formatTl(d.unclassifiedAnnualizedLossTl), formatPercent(share(d.unclassifiedAnnualizedLossTl))});
    html += row({T("Çözülmüş sorunlar"), formatTl(d.resolvedAnnualizedLossTl), formatPercent(share(d.resolvedAnnualizedLossTl))});
    html += QStringLiteral("</table></td></tr></table>");

    html += QStringLiteral("<p class='muted'>%1</p>")
                .arg(esc(T("Net fayda = yıllık kayıp × giderilebilir oran − çözüm maliyeti. En pahalı sorun en öncelikli "
                           "olmayabilir: ucuz ve etkili çözümler öne çıkar. Kök neden önceliği değil, önerilen aksiyonu "
                           "belirler.\nSenaryolar: güven katsayıları ± delta ve oran düşük/yüksek. Kötümser, ikisinin "
                           "birlikte kötü gittiği durumdur: bir olasılık değil, kötü durum sınırıdır.")));
    html += QStringLiteral("</body></html>");
    return html;
}

bool writeManagerReportPdf(const QString& path, const QString& html, QString* error)
{
    {
        // QPdfWriter dosyayı kapsam bitince kapatır; ancak ondan sonra yazılıp yazılmadığı denetlenebilir
        // (ör. aynı dosya bir PDF görüntüleyicide açıksa yazılamaz).
        QPdfWriter pdf(path);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(14, 12, 14, 12), QPageLayout::Millimeter);
        pdf.setTitle(QStringLiteral("AppPulse"));
        pdf.setCreator(QStringLiteral("AppPulse"));
        QTextDocument document;
        document.setHtml(html);
        document.print(&pdf);
    }
    const QFileInfo written(path);
    if (!written.exists() || written.size() == 0) {
        if (error) {
            *error = T("Dosya yazılamadı");
        }
        return false;
    }
    return true;
}

} // namespace apppulse::ui
