#pragma once
// -----------------------------------------------------------------------------
// IssueEffects - her sorunun TEK BAŞINA görüldüğü denemelerdeki etkisi (Tampon 13, S2)
// -----------------------------------------------------------------------------
// Sorun (docs/DOGRULAMA.md, S2): Bir denemede iki sorun birlikte görülünce eski kural
// ölçülen kaybı olaylara EŞİT bölüyordu. Hiç yavaşlatmayan bir B sorunu, A ile sık
// birlikte görüldüğü için A'nın kaybının yarısını alıyordu.
//
// Çözüm (onaylı 5 karar):
//   1. Kayıp, sorunların TEK BAŞINA etkisine göre paylaştırılır.
//   2. Tek başına etki = sorunun tek başına görüldüğü denemelerdeki ORTALAMA ölçülen
//      kayıp. Yavaş sayılmayan denemeler 0 olarak girer (etkisiz B'yi yakalayan budur).
//      İş türüne göre değil sorun bazında (daha çok veri). Şüpheli kaçış olayları
//      "birlikte görülme" sayılmaz (eşit bölmeye de katılmıyorlardı).
//   3. En az kMinimumSoloAttempts tek başına deneme yoksa etki "bilinmiyor".
//   4. Bilinmiyorsa o denemede eşit bölmeye dönülür ve pay "ayrıştırılamadı" diye
//      işaretlenir (LossShare::unseparated).
//   5. Bölme birimi OLAY değil SORUN: aynı hatanın 3 tekrarı 3 pay almaz.
//
// Neden ortalama, medyan değil? Tek başına denemelerin çoğu "yavaş değil" (0 dk) olabilir;
// medyan o zaman 0 çıkar ve gerçek bir sorunu da sıfırlardı. Ortalama, "bu sorun görülünce
// deneme başına beklenen kayıp" sorusunun doğrudan cevabıdır.
// Alternatif: Regresyon (tüm denemelerde sorunların etkisini birlikte tahmin etmek). Daha
// güçlü ama açıklaması ve test etmesi zor; ayrıca A ile B HİÇ ayrı görülmüyorsa o da
// ayıramaz. Bu yüzden basit ve şeffaf yöntem seçildi.

#include "application/LossCalculator.h"
#include "domain/TaskAttempt.h"

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace apppulse::application {

// Kaybın gidebileceği yer: bir sorun ya da (boşsa) "sınıflandırılmamış".
using IssueKey = std::optional<std::int64_t>;

// Karar 3: Grup sınırı, karşılaştırmalı kontrolle aynı (5).
inline constexpr int kMinimumSoloAttempts = 5;

// Ölçülen kaybın eşit/ağırlıklı bölünmesine bu olay katılır mı?
// Katılmayanlar: şüpheli kaçışlar (varsayım) ve terk edilen denemedeki kaçışlar (süreleri
// sistem dışında geçti, ölçülen kaybın ÜSTÜNE eklenir). Bkz. LossAllocation.h, Tampon 8.
bool joinsMeasuredSplit(const domain::TaskAttempt& attempt, const domain::UsageEvent& event);

// Denemenin ölçülen kaybını paylaşan sorunlar (her biri bir kez, ilk görülme sırasıyla).
std::vector<IssueKey> splittingIssueKeys(const domain::TaskAttempt& attempt);

struct IssueEffect {
    int soloAttempts = 0;           // sorunun tek başına görüldüğü ölçülmüş denemeler
    double totalLostMinutes = 0.0;  // bu denemelerin ölçülen kayıplarının toplamı

    double meanLostMinutes() const
    {
        return soloAttempts > 0 ? totalLostMinutes / soloAttempts : 0.0;
    }
};

class IssueEffects {
public:
    void addSoloAttempt(const IssueKey& key, double lostMinutes);

    // Yeterli veri varsa ortalama kayıp (dk), yoksa boş (karar 3).
    std::optional<double> knownEffect(const IssueKey& key) const;

    const std::map<IssueKey, IssueEffect>& all() const { return effects_; }

private:
    // std::map: optional<int64_t> karşılaştırılabilir (boş < dolu); sıralı ve deterministik.
    std::map<IssueKey, IssueEffect> effects_;
};

// Kaybı hesaplanmış bir deneme (analiz servisi her denemenin kaybını bir kez hesaplar).
struct MeasuredAttempt {
    const domain::TaskAttempt* attempt = nullptr;
    AttemptLoss loss;
};

// Yalnızca ÖLÇÜLMÜŞ denemeler (Measured ya da NotSlow) kullanılır: Aykırılar hesaba girmez,
// yedek tahminli denemelerde zaten olay başına kendi tahmini var (bölme yapılmıyor).
// Tek başına = bölmeye katılan olaylarının hepsi AYNI soruna ait (olaysız denemeler sayılmaz).
IssueEffects estimateIssueEffects(const std::vector<MeasuredAttempt>& attempts);

} // namespace apppulse::application
