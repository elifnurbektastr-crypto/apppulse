#pragma once
// -----------------------------------------------------------------------------
// EscapeCheckService - şüpheli kaçış tespiti ve "Bu işi başka yolla mı yaptın?" (Tampon 8)
// -----------------------------------------------------------------------------
// Dürüst sınır (PROJE_OZETI Bölüm 3): Ajan yoksa sistem çalışanın Excel'e geçtiğini GÖREMEZ;
// yalnızca işaretlerini yakalar ve çalışana sorar. (Tampon 18: Ajan, kurallardaki kaçış araçlarına
// geçişi ölçebilir; o ayrı bir veri kaynağıdır, bkz. docs/AJAN.md.)
//
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 16):
//   Şüpheli = denemede bir hata (sürtünme) olayı var
//             VE (iş terk edildi YA DA süre > 2 × beklenen süre)
//             VE denemede kaçış olayı yok VE daha önce sorulmamış.
//   Tespit edilince denemeye ŞÜPHELİ kaçış olayı eklenir (güven 0,30):
//     süre = aynı iş türünde TEYİT edilmiş kaçışların medyanı, hiç yoksa 15 dk;
//     sorun = denemedeki hata olayının sorunu (yoksa sınıflandırılmamış).
//   Cevap: "Evet" -> olay çalışan bildirimi olur (araç ve süre çalışanınki);
//          "Hayır" -> şüpheli olay silinir (hatanın ölçülen kaybı kalır).
//
// Neden 2 kat (yavaşlık eşiği 1,33 değil)? 1,33 çok fazla denemeyi işaretler ve
// çalışanı soruya boğar; soru yalnızca güçlü işarette sorulmalı. Değiştirilebilir sabit.

#include "application/IBaselineCalculator.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"
#include "domain/IEscapeCheckRepository.h"
#include "domain/ITaskAttemptRepository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace apppulse::application {

inline constexpr double kSuspicionDurationFactor = 2.0;   // süre > 2 × beklenen
inline constexpr double kDefaultEscapeMinutes = 15.0;     // teyitli kaçış örneği yoksa
inline constexpr const char* kUnknownTool = "bilinmiyor";  // şüpheli olayın aracı

enum class SuspicionReason {
    Abandoned,   // hata sonrası iş sistemde bitirilmedi
    TooLong      // hata var ve süre beklenenin 2 katından uzun
};

// Panelde listelenen, cevap bekleyen şüphe.
struct SuspectedEscape {
    std::int64_t attemptId = 0;
    std::int64_t suspectedEventId = 0;
    std::string taskType;
    std::string userCode;                       // anonim kod (KVKK: ad yok)
    domain::DateTime startedAt = domain::DateTime(2000, 1, 1);
    std::optional<double> durationMinutes;
    std::optional<double> expectedMinutes;
    SuspicionReason reason = SuspicionReason::Abandoned;
    std::optional<std::int64_t> issueId;
    double estimatedMinutes = 0.0;              // şüpheli olayın varsayılan süresi
};

// Yönetici görünümü (onaylı tasarım): Kimliksiz, iş türü başına TOPLU parametreler.
// Kullanıcı kodu, tarih-saat ya da tek tek deneme YOK; yönetici sorunu çözmek için
// "nerede, ne sıklıkta, hangi araca, ne kadar süreyle" kaçıldığını bilmeli, kimin değil.
//
// Küçük grup koruması: Teyitli ("evet") cevap sayısı kMinimumGroupForDetails'ten azsa
// araç dağılımı ve ortalama süre GİZLENİR (tek kişinin cevabı toplu rakamdan geri
// çıkarılamasın). Sayılar (bekleyen / evet / hayır) her zaman görünür.
inline constexpr int kMinimumGroupForDetails = 3;

struct EscapeSummary {
    std::string taskType;
    int pending = 0;      // cevap bekleyen şüphe
    int confirmed = 0;    // "evet"
    int denied = 0;       // "hayır"
    bool detailsHidden = true;                        // teyitli cevap < eşik
    std::vector<std::pair<std::string, int>> tools;   // araç -> sayı (çoktan aza); gizliyse boş
    std::optional<double> averageMinutes;             // teyitli kaçışların ortalama süresi; gizliyse boş
};

// --- Saf kurallar (ayrı ayrı test edilir) ---

// Deneme şüpheli mi, neden? (Sorulmuş olma durumunu çağıran denetler.)
std::optional<SuspicionReason> suspicionReason(const domain::TaskAttempt& attempt,
                                               std::optional<double> expectedMinutes,
                                               double durationFactor = kSuspicionDurationFactor);

// Aynı iş türünde teyit edilmiş (çalışan bildirimi / doğrulanmış) kaçışların medyan süresi;
// hiç yoksa kDefaultEscapeMinutes.
double estimatedEscapeMinutes(const std::string& taskType, const std::vector<domain::TaskAttempt>& attempts);

class EscapeCheckService {
public:
    // Bağımlılıklara sahip değil (referans). Deneme deposu const DEĞİL: tespit olay ekler.
    EscapeCheckService(domain::ITaskAttemptRepository& attempts, const IBaselineCalculator& baseline,
                       domain::IEscapeCheckRepository& checks);

    // Modüldeki yeni şüpheleri tespit edip şüpheli olaylarını ekler; eklenen sayısını döndürür.
    // Tekrar çağrılması güvenlidir: Zaten şüpheli olayı olan ya da cevaplanmış deneme atlanır.
    int detect(std::int64_t moduleId, const domain::Assumptions& assumptions);

    // Cevap bekleyen şüpheler (başlangıç zamanına göre). Kimlik içerir: yalnızca çalışanın
    // kendi ekranı (pendingFor) ve testler kullanır; yönetici paneli summarize kullanır.
    std::vector<SuspectedEscape> pending(std::int64_t moduleId, const domain::Assumptions& assumptions) const;

    // Çalışan ekranı: Yalnızca BU kullanıcının bekleyen soruları (verilen modüllerde).
    std::vector<SuspectedEscape> pendingFor(const std::vector<std::int64_t>& moduleIds, const std::string& userCode,
                                            const domain::Assumptions& assumptions) const;
    // Çalışan ekranı girişi (simülasyon) için: Bekleyen sorusu olan kullanıcı kodları (sıralı).
    std::vector<std::string> usersWithPending(const std::vector<std::int64_t>& moduleIds,
                                              const domain::Assumptions& assumptions) const;

    // Yönetici görünümü: Modüldeki iş türleri için kimliksiz toplu özet (yalnızca şüphe ya
    // da cevap olan iş türleri; iş türü adına göre sıralı).
    std::vector<EscapeSummary> summarize(std::int64_t moduleId) const;

    void confirm(std::int64_t attemptId, std::int64_t suspectedEventId, const std::string& altTool,
                 double minutesSpent, const domain::DateTime& answeredAt);
    void deny(std::int64_t attemptId, std::int64_t suspectedEventId, const domain::DateTime& answeredAt);

private:
    domain::ITaskAttemptRepository& attempts_;
    const IBaselineCalculator& baseline_;
    domain::IEscapeCheckRepository& checks_;
};

} // namespace apppulse::application
