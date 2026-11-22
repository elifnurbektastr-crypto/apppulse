// -----------------------------------------------------------------------------
// apppulse_ui - panelin giriş noktası ve KOMPOZİSYON KÖKÜ
// -----------------------------------------------------------------------------
// Somut sınıfların (SQLite depoları, hesaplayıcılar, servisler) oluşturulup
// birbirine bağlandığı TEK yer. Pencere (MainWindow) bunların yalnızca
// arayüzlerini görür. Konsol demosuyla (src/demo/main.cpp) aynı bağlama.
//
// Ömür: Tüm nesneler main() içinde, app.exec() boyunca yaşar. Pencere ve
// servisler onlara referans tutar; main bitene kadar hepsi geçerlidir.

#include "application/AnalyticsService.h"
#include "application/DashboardService.h"
#include "application/EscapeCheckService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "infrastructure/DemoScenario.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteEscapeCheckRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"
#include "ui/MainWindow.h"
#include "ui/UiText.h"

#include <QApplication>
#include <QMessageBox>
#include <QStyle>
#include <QStyleHints>

#include <exception>

using namespace apppulse;
using namespace apppulse::application;
using namespace apppulse::infrastructure;

namespace {

ui::DataIdentity toIdentity(const DemoSummary& demo)
{
    ui::DataIdentity identity;
    identity.organizationId = demo.organizationId;
    identity.applicationId = demo.applicationId;
    identity.organizationName = ui::toQString(demo.organizationName);
    identity.applicationName = ui::toQString(demo.applicationName);
    identity.sourceName = ui::toQString(demo.sourceName);
    identity.simulated = true;   // bu sürümde tek veri kaynağı simülatör
    return identity;
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    // Tutarlı görünüm: İşletim sisteminin (açık/koyu) temasından bağımsız olarak her
    // bilgisayarda aynı açık tema. Sunumda ekranın beklenmedik görünmesini önler;
    // kartlardaki renkler de bu açık temaya göre seçildi.
    // Not: Qt 6.8'de Fusion stili de Windows'un koyu modunu izler; bu yüzden açık
    // renk şemasını AYRICA istiyoruz (setColorScheme, Qt 6.8 ile geldi).
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setPalette(QApplication::style()->standardPalette());

    try {
        // Veritabanı programın yanında. Yol UTF-8 olarak SQLite'a gider
        // (QString::toStdString UTF-8 üretir; Türkçe karakterli yollarda da doğru).
        const std::string databasePath =
            (QCoreApplication::applicationDirPath() + QStringLiteral("/apppulse_demo.db")).toStdString();
        SqliteDatabase database(databasePath);

        QApplication::setOverrideCursor(Qt::WaitCursor);   // ilk açılışta demo kurulumu birkaç saniye sürer
        const DemoSummary demo = openOrCreateDemo(database, APPPULSE_SCHEMA_PATH);
        QApplication::restoreOverrideCursor();

        // --- Kompozisyon kökü -------------------------------------------------------
        SqliteTaskAttemptRepository attempts(database);   // const değil: kaçış teyidi olay ekler/değiştirir
        SqliteIssueRepository issues(database);   // const değil: panel kök nedeni değiştirebilir
        SqliteStructureRepository structure(database);   // const değil: panel yatırım tutarını değiştirebilir
        const SqliteTaskBaselineRepository baselines(database);
        SqliteAssumptionsRepository assumptions(database);   // const değil: panel kaydedebilir

        const ManualBaselineCalculator manual(baselines);
        const MedianBaselineCalculator median;
        const FallbackBaselineCalculator baselineCalculator(manual, median);
        const TimeBasedCostCalculator costCalculator;
        const AnalyticsService analytics(attempts, baselineCalculator, costCalculator);
        const NetBenefitStrategy strategy;
        const ImprovementPlanner planner(strategy);
        const ScenarioAnalyzer scenarios(analytics);
        const SqliteInterventionRepository interventions(database);
        const ImpactReportService impact(analytics, attempts, issues, interventions);
        const DashboardService dashboard(analytics, planner, scenarios, impact, structure, issues);
        SqliteEscapeCheckRepository escapeChecks(database);
        EscapeCheckService escapes(attempts, baselineCalculator, escapeChecks);

        ui::MainWindow window(dashboard, assumptions, issues, structure, escapes, toIdentity(demo), kDemoAnalysisStart,
                              kDemoAnalysisEnd,
                              [&database] { return toIdentity(recreateDemo(database)); });
        window.show();
        return app.exec();   // olay döngüsü: pencere kapanana kadar burada beklenir
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::critical(nullptr, QStringLiteral("AppPulse"), QString::fromUtf8(e.what()));
        return 1;
    }
}
