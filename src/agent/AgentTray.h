#pragma once
// -----------------------------------------------------------------------------
// AgentTray - AppPulse ölçüm ajanı: sistem tepsisi uygulaması (Tampon 18c)
// -----------------------------------------------------------------------------
// Onaylı tasarım (KVKK korumaları):
//   - GÖRÜNÜR çalışır: tepsi simgesi; menüde anonim kod, yazdığı klasör, Duraklat/Devam, "Ne
//     kaydediliyor?" ve Çık.
//   - İlk açılışta AYDINLATMA ve ONAY: Ne kaydedildiği, ne kaydedilmediği yazar; kabul edilmezse
//     ajan hiçbir şey kaydetmeden kapanır.
//   - Kişi adı yok: İlk açılışta rastgele anonim kod üretilir (Windows kullanıcı adı KULLANILMAZ).
//     Kod ve ayarlar yalnızca bu bilgisayarda: %APPDATA%\AppPulse\ajan.ini
//   - Yalnızca kurallar.csv'deki uygulamalar ekran/hata/kaçış olarak yazılır; ham başlık yazılmaz.
//
// Ayarlar (ajan.ini; "--ayar <dosya>" ile şirketin hazır ayar dosyası verilebilir):
//   kod      = rastgele anonim kod (ilk açılışta üretilir)
//   klasor   = olay günlüğünün yazılacağı ORTAK klasör (onaylı karar A, ör. \\sunucu\AppPulse\olaylar);
//              boşsa ya da yazılamıyorsa Belgeler\AppPulse\olaylar (elle taşınır)
//   kurallar = eşleme kuralları dosyası; boşsa programın yanındaki kurallar.csv
//   onay     = aydınlatma metni kabul edildi mi
// Günlük dosyası: <klasor>\<kod>.csv (dosya adında da yalnızca kod var).

#include "infrastructure/ActivityRecorder.h"

#include <QObject>
#include <QString>

#include <memory>

class QAction;
class QSystemTrayIcon;
class QTimer;

namespace apppulse::agent {

class AgentTray : public QObject {
    Q_OBJECT

public:
    AgentTray();
    ~AgentTray() override;

    // Ayarları yükler, gerekirse onay ister. false: ajan çalışmamalı (onay yok ya da kural hatası).
    bool start();

private:
    void tick();                 // saniyede bir: örnek al, olayları yaz
    void togglePause();
    void quit();
    void showWhatIsRecorded();
    void append(const std::vector<infrastructure::ActivityEvent>& events);
    bool writeLines(const QString& folder, const std::string& lines);
    void updateMenu();

    std::unique_ptr<infrastructure::ActivityRecorder> recorder_;
    QString folder_;            // o an yazılan klasör
    QString sharedFolder_;      // ayarlardaki ortak klasör (boş olabilir)
    QString localFolder_;       // yedek: Belgeler\AppPulse\olaylar
    bool paused_ = false;
    bool warnedFallback_ = false;

    QSystemTrayIcon* tray_ = nullptr;
    QTimer* timer_ = nullptr;
    QAction* infoAction_ = nullptr;
    QAction* pauseAction_ = nullptr;
};

} // namespace apppulse::agent
