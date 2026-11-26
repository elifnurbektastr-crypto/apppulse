#pragma once
// -----------------------------------------------------------------------------
// OverviewPage - "Genel bakış" (Tampon 19a)
// -----------------------------------------------------------------------------
// Yöneticinin ilk gördüğü ekran; yazı yerine rakam ve grafik:
//   1. satır: 4 kart (yıllık kayıp, bu dönem kayıp, önerilen düzeltmeler, yatırım sızıntısı)
//   2. satır: haftalık kayıp eğrisi | kaybın nedenleri (halka)
//   3. satır: nerede? (yerler) | veri güveni (çubuklar) | ilk 3 karar
// Açıklamaların hepsi kart başlıklarındaki ⓘ ipuçlarında. Hesap yok: rakamlar DashboardData ve
// DashboardTrend'den gelir (application katmanı); bu sınıf yalnızca gösterir.

#include "application/DashboardService.h"
#include "ui/IDashboardView.h"

#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

class QGridLayout;
class QLabel;
class QProgressBar;

namespace apppulse::ui {

class AreaTrendChart;
class DonutChart;
class KpiCard;
class RankedBarChart;

class OverviewPage : public QWidget, public IDashboardView {
public:
    explicit OverviewPage(QWidget* parent = nullptr);

    // showData'dan ÖNCE çağrılır. comparisonCaption: "önceki aya göre" / "önceki döneme göre".
    void setTrend(const application::DashboardTrend& trend, const QString& comparisonCaption);

    void showData(const application::DashboardData& dashboard) override;

    // Tampon 20a: Yıllık kayıp kartındaki "Nasıl hesaplandı?" tıklanınca (dökümü MainWindow gösterir:
    // varsayımlar orada). std::function: sayfa, dökümün nasıl gösterildiğini bilmez.
    void setExplainAnnualLoss(std::function<void()> handler) { onExplainAnnualLoss_ = std::move(handler); }

    // Tampon 21e: Kartlar (kimlik, başlık) — Ayarlar sayfası listeler; gizlenenler gösterilmez.
    static std::vector<std::pair<QString, QString>> cardTitles();
    void setHiddenCards(const QStringList& ids);

private:
    struct Meter {
        QProgressBar* bar = nullptr;
        QLabel* value = nullptr;
    };
    Meter addMeter(QGridLayout* grid, int row, const QString& label, const QString& tooltip);
    static void setMeter(const Meter& meter, std::optional<double> ratio);

    KpiCard* annualLoss_ = nullptr;
    KpiCard* periodLoss_ = nullptr;
    KpiCard* netBenefit_ = nullptr;
    KpiCard* leakage_ = nullptr;
    AreaTrendChart* trendChart_ = nullptr;
    DonutChart* causes_ = nullptr;
    RankedBarChart* places_ = nullptr;
    Meter measured_;
    Meter weighted_;
    Meter classified_;
    QGridLayout* decisions_ = nullptr;

    std::optional<application::DashboardTrend> trend_;
    QString comparisonCaption_;
    std::function<void()> onExplainAnnualLoss_;
    std::map<QString, QWidget*> cardWidgets_;   // Tampon 21e: kimlik -> kart
};

} // namespace apppulse::ui
