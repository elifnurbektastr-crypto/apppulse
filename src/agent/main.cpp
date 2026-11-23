// -----------------------------------------------------------------------------
// apppulse_agent - AppPulse ölçüm ajanı (Tampon 18c, Windows)
// -----------------------------------------------------------------------------
// Çalışanın bilgisayarında arka planda (görünür tepsi simgesiyle) çalışır; şirketin yazılımında
// hangi ekranda ne kadar süre geçtiğini olay günlüğüne yazar. Ayrıntılar: AgentTray.h.

#include "agent/AgentTray.h"

#include <QApplication>
#include <QMessageBox>
#include <QStyle>
#include <QStyleHints>
#include <QSystemTrayIcon>

#include <exception>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);   // panelle aynı açık tema
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setPalette(QApplication::style()->standardPalette());
    QApplication::setQuitOnLastWindowClosed(false);   // pencere yok; tepsi simgesi kapanınca çıkılır

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::critical(nullptr, QStringLiteral("AppPulse ölçüm ajanı"),
                              QStringLiteral("Sistem tepsisi yok: Ajan görünür çalışamayacağı için başlatılmadı."));
        return 1;
    }
    try {
        apppulse::agent::AgentTray agent;
        if (!agent.start()) {
            return 0;   // onay verilmedi ya da kural hatası: hiçbir şey kaydedilmedi
        }
        return app.exec();
    } catch (const std::exception& e) {
        QMessageBox::critical(nullptr, QStringLiteral("AppPulse ölçüm ajanı"), QString::fromUtf8(e.what()));
        return 1;
    }
}
