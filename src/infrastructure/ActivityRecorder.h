#pragma once
// -----------------------------------------------------------------------------
// ActivityRecorder - ajanın kayıt çekirdeği (Tampon 18c; Qt'siz, Windows'suz, test edilebilir)
// -----------------------------------------------------------------------------
// Ajan her saniye "önde hangi pencere var, kullanıcı kaç saniyedir dokunmadı" örneği alır
// (WindowSample) ve bu sınıfa verir. Sınıf, olay günlüğüne YAZILACAK olayları döndürür:
// yalnızca DEĞİŞİKLİK olunca olay üretilir (aynı ekranda kalmak yeni satır yazmaz).
//
// KVKK (onaylı kararlar): Ham başlık ve uygulama adı burada eşlemede kullanılır ve atılır;
// dönen olaylarda yalnızca kuralın ekran/sorun/araç adı vardır. Kurala uymayan her pencere
// "DIGER"dir (hangi uygulama olduğu yazılmaz). Kişi adı yerine rastgele anonim kod.
//
// Boşta kalma: Kullanıcı kIdleThresholdMinutes (2 dk) dokunmazsa BOSTA yazılır; zamanı SON
// DOKUNUŞ anıdır (boşta geçen sürenin tamamı düşülsün). Dokununca AKTIF yazılır.

#include "infrastructure/ActivityLog.h"
#include "infrastructure/ActivityRules.h"

#include <optional>
#include <random>
#include <string>
#include <vector>

namespace apppulse::infrastructure {

struct WindowSample {
    domain::DateTime at = domain::DateTime(2000, 1, 1);
    std::string application;   // önde olan pencerenin programı (ör. "erp.exe"); yoksa boş
    std::string title;         // pencere başlığı (UTF-8); YALNIZCA eşleme için, saklanmaz
    double idleSeconds = 0.0;  // son klavye/fare kullanımından beri geçen süre
};

class ActivityRecorder {
public:
    ActivityRecorder(ActivityRules rules, std::string userCode);

    // Yeni örnek -> günlüğe eklenecek olaylar (çoğu zaman boş).
    std::vector<ActivityEvent> observe(const WindowSample& sample);

    // Ajan duraklatıldı ya da kapandı: Açık bir ekran varsa DIGER yazılır (iş orada biter).
    std::vector<ActivityEvent> stop(const domain::DateTime& at);

    const std::string& userCode() const { return userCode_; }

private:
    // Son yazılan durumun özeti; değişince yeni olay.
    struct State {
        ActivityKind kind = ActivityKind::Other;
        std::string module;
        std::string taskType;
        std::string name;
        bool operator==(const State& o) const
        {
            return kind == o.kind && module == o.module && taskType == o.taskType && name == o.name;
        }
    };

    ActivityEvent eventFor(const State& state, const domain::DateTime& at) const;

    ActivityRules rules_;
    std::string userCode_;
    std::optional<State> last_;   // boş = henüz bir şey yazılmadı
    bool idle_ = false;
};

// Günlük dosyasının başlık satırı ve bir olayın satırı (CRLF ile biten, Excel uyumlu).
std::string activityLogHeader();
std::string formatActivityEvent(const ActivityEvent& event);

// Rastgele anonim kod (6 karakter; karışan harfler yok: I, O, 0, 1). Kişi adından TÜRETİLMEZ
// (kullanıcının açık isteği: patron kişilerin isimlerini görmemeli); bağ yalnızca çalışanın
// bilgisayarındaki ayar dosyasında kalır.
std::string generateAnonymousCode(std::mt19937& random);

} // namespace apppulse::infrastructure
