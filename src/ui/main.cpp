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

#include "ui/Translate.h"
#include "application/DashboardService.h"
#include "application/EscapeCheckService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ImprovementPlanner.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "application/NetBenefitStrategy.h"
#include "application/TimeBasedCostCalculator.h"
#include "application/AnalysisPeriod.h"
#include "application/FixRecording.h"
#include "infrastructure/ActivityLog.h"
#include "infrastructure/SqliteTransaction.h"
#include "infrastructure/CsvImport.h"
#include "infrastructure/DataCatalog.h"
#include "infrastructure/CsvImporter.h"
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
#include "ui/Theme.h"
#include "ui/AppSettings.h"
#include "ui/Languages.h"
#include "ui/UiText.h"

#include <QApplication>
#include <QDir>
#include <QDateTime>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QTranslator>

#include <stdexcept>
#include <QMessageBox>
#include <QStyle>
#include <QStyleHints>

#include <exception>
#include <filesystem>

using namespace apppulse;
using namespace apppulse::application;
using namespace apppulse::infrastructure;
using apppulse::ui::T;   // Tampon 21e-2: çevrilebilir metin

namespace {

// Tampon 18a: Veri klasörü (schema.sql, import/). Önce programın YANINDAKİ data/ klasörü (dağıtılan
// paket: başka bilgisayarda yalnızca bu vardır), yoksa derlemenin yapıldığı kaynak klasörü
// (geliştirme). Derleme yolu yalnızca son çare: başka bilgisayarda o yol yoktur.
QString dataFolder()
{
    const QString packaged = QCoreApplication::applicationDirPath() + QStringLiteral("/data");
    if (QFileInfo::exists(packaged + QStringLiteral("/schema.sql"))) {
        return packaged;
    }
    return QFileInfo(QString::fromUtf8(APPPULSE_SCHEMA_PATH)).absolutePath();
}

ui::DataIdentity toIdentity(const DemoSummary& demo)
{
    ui::DataIdentity identity;
    identity.organizationId = demo.organizationId;
    identity.applicationId = demo.applicationId;
    identity.organizationName = ui::toQString(demo.organizationName);
    identity.applicationName = ui::toQString(demo.applicationName);
    identity.sourceName = ui::toQString(demo.sourceName);
    identity.simulated = true;
    identity.isDemo = true;
    identity.periodStart = kDemoAnalysisStart;
    identity.periodEnd = kDemoAnalysisEnd;
    return identity;
}

// Tampon 17c / 18d: Klasörü oku, denetle, yeni kurum olarak yaz. Hata varsa hiçbir şey eklenmez.
// CSV (denemeler.csv) ve ajan günlükleri (<kod>.csv) aynı akıştan geçer; yalnızca okuyucu ve etiket farklı.
constexpr int kShownImportErrors = 20;   // karar 5: ilk 20 hata gösterilir

enum class SourceKind { Csv, Agent };

ui::ImportOutcome importDataFolder(SqliteDatabase& database, const QString& folder, std::int64_t copyAssumptionsFrom,
                                   SourceKind kind)
{
    ui::ImportOutcome outcome;
    // Windows'ta Türkçe karakterli klasör adları: std::filesystem::path geniş karakterle kurulur.
    const std::filesystem::path path(QDir::toNativeSeparators(folder).toStdWString());
    const ImportData data = kind == SourceKind::Agent ? readActivityFolder(path) : readImportFolder(path);
    if (!data.ok()) {
        outcome.totalErrors = static_cast<int>(data.errors.size());
        for (std::size_t i = 0; i < data.errors.size() && i < static_cast<std::size_t>(kShownImportErrors); ++i) {
            outcome.errors << ui::toQString(data.errors[i].toString());
        }
        return outcome;
    }
    const QString sourceName = QFileInfo(folder).fileName();
    const std::string label = kind == SourceKind::Agent ? "Ajan" : "CSV";
    // Tampon 21c: SIMULE_VERI.txt işareti kurumla birlikte saklanır (listeden geri dönüldüğünde de etiket doğru).
    const bool simulatedFolder = QFileInfo::exists(QDir(folder).filePath(QStringLiteral("SIMULE_VERI.txt")));
    const ImportSummary summary =
        importIntoDatabase(database, data, sourceName.toStdString(), copyAssumptionsFrom, label, simulatedFolder);

    ui::DataIdentity identity;
    identity.organizationId = summary.organizationId;
    identity.applicationId = summary.applicationId;
    identity.organizationName = ui::toQString(summary.organizationName);
    identity.applicationName = ui::toQString(summary.applicationName);
    identity.sourceName = QStringLiteral("%1 (%2)").arg(QString::fromStdString(label), sourceName);
    // Tampon 19c: Klasörde SIMULE_VERI.txt varsa veri simülasyondur ve öyle etiketlenir (Bölüm 10).
    // Neden işaret dosyası? Sentetik örnek klasörler (ornek, kabul_testi, ajan_ornek) gerçek ölçüm gibi
    // görünüyordu; veriyi üreten, klasöre bunu yazar. Alternatif (kullanıcıya sormak) her yüklemede soru demekti.
    identity.simulated = simulatedFolder;
    if (identity.simulated) {
        identity.sourceName += T(" · simülasyon");
    }
    identity.periodStart = summary.period.start;
    identity.periodEnd = summary.period.end;
    identity.fullMonthPeriod = summary.period.fullMonth;
    outcome.identity = identity;
    outcome.summary = T("%1 deneme, %2 modül, %3 sorun").arg(summary.attemptCount).arg(summary.moduleCount)
                          .arg(summary.issueCount)
                    + (summary.defaultedIssueCount > 0
                           ? T(" (%1'i sorunlar.csv'de yok: varsayılanla)").arg(summary.defaultedIssueCount)
                           : QString());
    return outcome;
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
    // Tampon 21e: Kullanıcı tercihleri (tema, vurgu, yazı boyutu, para birimi) pencereler oluşmadan uygulanır.
    const ui::AppSettings settings = ui::AppSettings::load();
    ui::theme::Appearance appearance;
    appearance.dark = settings.dark;
    appearance.accent = settings.accent;
    appearance.fontPx = settings.fontPx;
    ui::theme::applyAppearance(appearance);
    ui::setCurrencySymbol(settings.currency);
    // Tampon 21e-2: Dil. Türkçe kaynak dildir (çeviri dosyası gerekmez). Diğer dillerde AppPulse çevirisi ve Qt'nin
    // kendi düğme metinleri ("Evet/Hayır") yüklenir; Arapçada arayüz sağdan sola aynalanır.
    ui::setUiLanguage(settings.language);
    static QTranslator appTranslator;
    static QTranslator qtTranslator;
    const QString translations = QCoreApplication::applicationDirPath() + QStringLiteral("/translations");
    if (settings.language != QStringLiteral("tr")
        && appTranslator.load(QStringLiteral("apppulse_") + settings.language, translations)) {
        QCoreApplication::installTranslator(&appTranslator);
    }
    if (qtTranslator.load(QStringLiteral("qtbase_") + settings.language, translations)
        || qtTranslator.load(QStringLiteral("qtbase_") + settings.language,
                             QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(&qtTranslator);
    }
    if (const ui::LanguageInfo* language = ui::findLanguage(settings.language); language && language->rightToLeft) {
        QApplication::setLayoutDirection(Qt::RightToLeft);
    }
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
        const QString data = dataFolder();
        // toStdString UTF-8 üretir; şema okuyucu yolu UTF-8 olarak açar (Türkçe karakterli klasör).
        DemoSummary demo = openOrCreateDemo(database, (data + QStringLiteral("/schema.sql")).toStdString());   // demo yenilenince güncellenir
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

        ui::DataSourceActions actions;
        actions.regenerateDemo = [&database, &demo] {
            demo = recreateDemo(database);
            return toIdentity(demo);
        };
        actions.showDemo = [&demo] { return toIdentity(demo); };
        actions.importFolder = [&database](const QString& folder, std::int64_t copyFrom) {
            return importDataFolder(database, folder, copyFrom, SourceKind::Csv);
        };
        actions.importAgentFolder = [&database](const QString& folder, std::int64_t copyFrom) {
            return importDataFolder(database, folder, copyFrom, SourceKind::Agent);
        };
        // Tampon 20c: iki yazma (iyileştirme kaydı + sorun durumu) tek işlemde: ya ikisi ya hiçbiri.
        actions.markFixApplied = [&database](std::int64_t issueId, const domain::DateTime& appliedAt,
                                             const QString& note) {
            SqliteTransaction transaction(database);
            SqliteIssueRepository fixIssues(database);
            SqliteInterventionRepository fixes(database);
            const QDateTime clock = QDateTime::currentDateTime();
            const domain::DateTime now(clock.date().year(), clock.date().month(), clock.date().day(), clock.time().hour(),
                               clock.time().minute());
            markFixApplied(fixIssues, fixes, issueId, appliedAt,
                           note.trimmed().isEmpty() ? std::nullopt : std::optional<std::string>(note.toStdString()),
                           now);
            transaction.commit();
        };
        // Tampon 21c: kayıtlı veri kaynakları. Demo kendi dönemiyle; diğerleri verilerinin son tam ayıyla.
        actions.listSources = [&database, &demo] {
            std::vector<ui::DataSourceEntry> entries;
            for (const DataSourceInfo& info : listDataSources(database)) {
                ui::DataSourceEntry entry;
                entry.firstAttempt = info.firstAttempt;
                entry.lastAttempt = info.lastAttempt;
                entry.attemptCount = info.attemptCount;
                if (info.organizationId == demo.organizationId) {
                    entry.identity = toIdentity(demo);
                    entry.label = T("Demo");
                } else {
                    if (!info.firstAttempt) {
                        continue;   // denemesi olmayan kurum gösterilmez (analiz edilecek bir şey yok)
                    }
                    const AnalysisPeriod period = chooseAnalysisPeriod(*info.firstAttempt, *info.lastAttempt);
                    entry.identity.organizationId = info.organizationId;
                    entry.identity.applicationId = info.applicationId;
                    entry.identity.organizationName = ui::toQString(info.organizationName);
                    entry.identity.applicationName = ui::toQString(info.applicationName);
                    entry.identity.sourceName = ui::toQString(info.organizationName)
                                              + (info.simulated ? T(" · simülasyon") : QString());
                    entry.identity.simulated = info.simulated;
                    entry.identity.periodStart = period.start;
                    entry.identity.periodEnd = period.end;
                    entry.identity.fullMonthPeriod = period.fullMonth;
                    entry.label = ui::toQString(info.organizationName);
                }
                entries.push_back(std::move(entry));
            }
            return entries;
        };
        actions.deleteSource = [&database](std::int64_t organizationId) { deleteOrganization(database, organizationId); };
        // Klasör seçimi data/import'ta açılsın (yoksa data/): kendi verin burada, depoya girmez.
        actions.importStartFolder =
            QDir(data + QStringLiteral("/import")).exists() ? data + QStringLiteral("/import") : data;

        // Tampon 19c: --ajan-yukle <klasör>: açılışta bu ajan klasörünü yükle (sunum / ekran görüntüsü için).
        // Menüdeki "Ajan günlüklerini yükle" ile AYNI yol: yeni kurum olarak eklenir.
        const QStringList arguments = QCoreApplication::arguments();
        ui::DataIdentity startIdentity = toIdentity(demo);
        const qsizetype loadIndex = arguments.indexOf(QStringLiteral("--ajan-yukle"));
        if (loadIndex >= 0 && loadIndex + 1 < arguments.size()) {
            const ui::ImportOutcome loaded =
                importDataFolder(database, arguments.at(loadIndex + 1), demo.organizationId, SourceKind::Agent);
            if (!loaded.identity.has_value()) {
                throw std::runtime_error("Ajan klasörü yüklenemedi: "
                                         + (loaded.errors.isEmpty() ? std::string() : loaded.errors.first().toStdString()));
            }
            startIdentity = *loaded.identity;
        }
        // Tampon 21e: --ajan-yukle yoksa en son bakılan veri kaynağına dön (yeniden başlatmada kaybolmasın).
        if (loadIndex < 0 && settings.lastSource && actions.listSources) {
            for (const ui::DataSourceEntry& entry : actions.listSources()) {
                if (entry.identity.organizationId == *settings.lastSource) {
                    startIdentity = entry.identity;
                }
            }
        }
        ui::MainWindow window(dashboard, assumptions, issues, structure, escapes, startIdentity, std::move(actions),
                              settings);
        // Tampon 19a (geliştirici aracı): --ekran-goruntusu <klasör> -> her sayfanın PNG'si, sonra çıkış.
        // WA_DontShowOnScreen: pencere normal çizilir ama ekranda görünmez (kullanıcının çalışmasını bölmez).
        const qsizetype shotIndex = arguments.indexOf(QStringLiteral("--ekran-goruntusu"));
        if (shotIndex >= 0 && shotIndex + 1 < arguments.size()) {
            window.setAttribute(Qt::WA_DontShowOnScreen);
            window.resize(1600, 960);
            window.show();
            window.saveScreenshots(arguments.at(shotIndex + 1));
            return 0;
        }
        window.show();
        return app.exec();   // olay döngüsü: pencere kapanana kadar burada beklenir
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::critical(nullptr, QStringLiteral("AppPulse"), QString::fromUtf8(e.what()));
        return 1;
    }
}
