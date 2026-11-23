#include "agent/AgentTray.h"

#include "agent/WindowsProbe.h"
#include "infrastructure/ActivityRules.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTimer>

#include <random>

namespace apppulse::agent {

using namespace apppulse::infrastructure;

namespace {

constexpr int kSampleIntervalMs = 1000;   // saniyede bir örnek
constexpr int kShownRuleErrors = 10;

QSettings settings()
{
    // "--ayar <dosya>": Şirketin önceden hazırladığı ayar dosyası (ortak klasör, kurallar) ya da
    // deneme. Yoksa %APPDATA%\AppPulse\ajan.ini (yalnızca bu bilgisayarda, yalnızca bu kullanıcı için).
    // QSettings kopyalanamaz; C++17'de geçici nesne döndürmek kopya gerektirmez.
    const QStringList args = QCoreApplication::arguments();
    const qsizetype at = args.indexOf(QStringLiteral("--ayar"));
    if (at >= 0 && at + 1 < args.size()) {
        return QSettings(args.at(at + 1), QSettings::IniFormat);
    }
    return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("AppPulse"), QStringLiteral("ajan"));
}

QString explanationText(const QString& code)
{
    return QStringLiteral(
               "AppPulse ölçüm ajanı, şirketin yazılımında işlerin ne kadar sürdüğünü ölçer.\n\n"
               "KAYDEDİLEN:\n"
               "• Yalnızca kurallar dosyasında tanımlı programların hangi EKRANINDA ne kadar süre geçtiği\n"
               "• Bu programlardaki hata pencereleri ve iş sırasında kaçış araçlarına (ör. Excel) geçişler\n"
               "• 2 dakikadan uzun boşta kalma (süreden düşülür)\n\n"
               "KAYDEDİLMEYEN:\n"
               "• Adınız, kullanıcı adınız, bilgisayar adınız (yalnızca rastgele bir kod: %1)\n"
               "• Pencere başlıkları, yazdıklarınız, ekran görüntüsü, dosya içerikleri\n"
               "• Kurallarda olmayan programlar (hangisi olduğu bile yazılmaz)\n\n"
               "Yöneticiniz kişi bazında hiçbir şey görmez; rakamlar modül ve ekran bazında toplanır.\n"
               "Ajanı istediğiniz zaman tepsi simgesinden duraklatabilir ya da kapatabilirsiniz.")
        .arg(code);
}

QString readUtf8(const QString& path, bool& ok)
{
    QFile file(path);
    ok = file.open(QIODevice::ReadOnly);
    return ok ? QString::fromUtf8(file.readAll()) : QString();
}

} // namespace (anonim)

AgentTray::AgentTray() = default;
AgentTray::~AgentTray() = default;

bool AgentTray::start()
{
    QSettings ini = settings();

    // 1) Anonim kod: ilk açılışta rastgele (kişi adından türetilmez).
    QString code = ini.value(QStringLiteral("kod")).toString();
    if (code.isEmpty()) {
        std::random_device seed;
        std::mt19937 random(seed());
        code = QString::fromStdString(generateAnonymousCode(random));
        ini.setValue(QStringLiteral("kod"), code);
    }

    // 2) Aydınlatma ve onay (bir kez). Kabul edilmezse hiçbir şey kaydedilmez.
    if (!ini.value(QStringLiteral("onay"), false).toBool()) {
        QMessageBox box(QMessageBox::Information, QStringLiteral("AppPulse ölçüm ajanı"), explanationText(code));
        QPushButton* accept = box.addButton(QStringLiteral("Kabul ediyorum"), QMessageBox::AcceptRole);
        box.addButton(QStringLiteral("Vazgeç"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() != accept) {
            return false;
        }
        ini.setValue(QStringLiteral("onay"), true);
        ini.setValue(QStringLiteral("onay_zamani"), QDateTime::currentDateTime().toString(Qt::ISODate));
    }

    // 3) Kurallar.
    QString rulesPath = ini.value(QStringLiteral("kurallar")).toString();
    if (rulesPath.isEmpty()) {
        rulesPath = QCoreApplication::applicationDirPath() + QStringLiteral("/kurallar.csv");
    }
    bool readOk = false;
    const QString rulesText = readUtf8(rulesPath, readOk);
    ActivityRules rules = readOk ? parseActivityRules(rulesText.toStdString()) : ActivityRules{};
    if (!readOk || !rules.ok()) {
        QString message = readOk ? QStringLiteral("Kurallar dosyasında hata var:\n")
                                 : QStringLiteral("Kurallar dosyası okunamadı:\n") + QDir::toNativeSeparators(rulesPath);
        for (int i = 0; readOk && i < static_cast<int>(rules.errors.size()) && i < kShownRuleErrors; ++i) {
            message += QStringLiteral("\n") + QString::fromStdString(rules.errors[static_cast<std::size_t>(i)].toString());
        }
        QMessageBox::critical(nullptr, QStringLiteral("AppPulse ölçüm ajanı"), message);
        return false;
    }
    recorder_ = std::make_unique<ActivityRecorder>(std::move(rules), code.toStdString());

    // 4) Yazılacak klasör: ortak klasör (karar A), yoksa yerel Belgeler\AppPulse\olaylar.
    sharedFolder_ = ini.value(QStringLiteral("klasor")).toString();
    localFolder_ = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                 + QStringLiteral("/AppPulse/olaylar");
    folder_ = sharedFolder_.isEmpty() ? localFolder_ : sharedFolder_;

    // 5) Tepsi simgesi ve menü (görünür çalışma).
    tray_ = new QSystemTrayIcon(QApplication::style()->standardIcon(QStyle::SP_ComputerIcon), this);
    auto* menu = new QMenu();   // tepsi menüsünün ebeveyni olamaz; yıkıcıda değil, uygulama kapanınca silinir
    infoAction_ = menu->addAction(QString());
    infoAction_->setEnabled(false);
    menu->addSeparator();
    pauseAction_ = menu->addAction(QStringLiteral("Duraklat"));
    connect(pauseAction_, &QAction::triggered, this, [this] { togglePause(); });
    connect(menu->addAction(QStringLiteral("Ne kaydediliyor?")), &QAction::triggered, this,
            [this] { showWhatIsRecorded(); });
    menu->addSeparator();
    connect(menu->addAction(QStringLiteral("Çık")), &QAction::triggered, this, [this] { quit(); });
    connect(qApp, &QCoreApplication::aboutToQuit, menu, &QObject::deleteLater);
    tray_->setContextMenu(menu);
    updateMenu();
    tray_->show();

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, [this] { tick(); });
    timer_->start(kSampleIntervalMs);
    return true;
}

void AgentTray::tick()
{
    if (paused_) {
        return;
    }
    append(recorder_->observe(sampleForegroundWindow()));
}

void AgentTray::togglePause()
{
    paused_ = !paused_;
    if (paused_) {
        append(recorder_->stop(sampleForegroundWindow().at));   // açık iş burada biter
    }
    updateMenu();
}

void AgentTray::quit()
{
    if (!paused_) {
        append(recorder_->stop(sampleForegroundWindow().at));
    }
    QCoreApplication::quit();
}

void AgentTray::showWhatIsRecorded()
{
    QMessageBox::information(nullptr, QStringLiteral("AppPulse ölçüm ajanı"),
                             explanationText(QString::fromStdString(recorder_->userCode()))
                                 + QStringLiteral("\n\nGünlük: ")
                                 + QDir::toNativeSeparators(folder_ + QStringLiteral("/")
                                                            + QString::fromStdString(recorder_->userCode())
                                                            + QStringLiteral(".csv")));
}

void AgentTray::append(const std::vector<ActivityEvent>& events)
{
    if (events.empty()) {
        return;
    }
    std::string lines;
    for (const ActivityEvent& e : events) {
        lines += formatActivityEvent(e);
    }
    if (writeLines(folder_, lines)) {
        return;
    }
    // Ortak klasöre yazılamadı (ağ yok vb.): yerel klasöre geç, bir kez haber ver.
    if (folder_ != localFolder_ && writeLines(localFolder_, lines)) {
        folder_ = localFolder_;
        if (!warnedFallback_) {
            warnedFallback_ = true;
            tray_->showMessage(QStringLiteral("AppPulse"),
                               QStringLiteral("Ortak klasöre yazılamadı; kayıtlar Belgeler\\AppPulse\\olaylar "
                                              "klasörüne yazılıyor."),
                               QSystemTrayIcon::Warning);
        }
        updateMenu();
    }
}

bool AgentTray::writeLines(const QString& folder, const std::string& lines)
{
    if (!QDir().mkpath(folder)) {
        return false;
    }
    QFile file(folder + QStringLiteral("/") + QString::fromStdString(recorder_->userCode()) + QStringLiteral(".csv"));
    const bool isNew = !file.exists();
    if (!file.open(QIODevice::Append)) {
        return false;
    }
    const std::string text = (isNew ? "\xEF\xBB\xBF" + activityLogHeader() : std::string()) + lines;   // BOM: Excel
    return file.write(text.data(), static_cast<qint64>(text.size())) == static_cast<qint64>(text.size());
}

void AgentTray::updateMenu()
{
    const QString code = QString::fromStdString(recorder_->userCode());
    infoAction_->setText(QStringLiteral("Kod: %1 · %2").arg(code, QDir::toNativeSeparators(folder_)));
    pauseAction_->setText(paused_ ? QStringLiteral("Devam et") : QStringLiteral("Duraklat"));
    tray_->setToolTip(paused_ ? QStringLiteral("AppPulse ölçüm ajanı: DURAKLATILDI")
                              : QStringLiteral("AppPulse ölçüm ajanı: ölçüyor (kod %1)").arg(code));
}

} // namespace apppulse::agent
