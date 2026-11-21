#pragma once
// -----------------------------------------------------------------------------
// FrictionEvent - sürtünme olayı: hata, yavaşlık, tekrar deneme, terk
// -----------------------------------------------------------------------------
// Örnek (Bölüm 3): Çalışan ERP'de stok güncellerken 3 kez hata alır.
//   FrictionEvent(zaman, OTOMATIK, FrictionKind::Hata, severity = 2, retryCount = 3)
//
// Yedek kayıp tahmini = retryCount × minutesPerRetry  (Bölüm 7.2)
//   retryCount boşsa (bilinmiyorsa) 0 sayılır: Uydurma bir tekrar sayısı
//   eklemek yerine "bilinen ek kayıp yok" deriz. Zaten asıl kayıp ölçülen
//   süreden gelir; bu yalnızca baseline yokken kullanılan yedektir.
//
// "final": Bu sınıftan başka sınıf türetilemez. Neden? Hiyerarşiyi bilerek
// sığ tutuyoruz (Karar 4: üçüncü tür eklenirse tablo yapısı da değişecek).
// final ayrıca derleyiciye sanal çağrıları hızlandırma imkânı verir.

#include "domain/UsageEvent.h"

#include <optional>

namespace apppulse::domain {

class FrictionEvent final : public UsageEvent {
public:
    // Neden severity ve retryCount std::optional<int>?
    //   Şemada bu sütunlar boş (NULL) olabiliyor: Simülatör her zaman bilir,
    //   ama bir CSV kaydında şiddet bilgisi olmayabilir. "Bilinmiyor" durumunu
    //   0 gibi sahte bir değerle göstermek yanıltıcı olurdu (0 tekrar ≠ bilinmiyor).
    //
    // severity: 1 (düşük) - 3 (yüksek), retryCount: >= 0
    FrictionEvent(DateTime occurredAt, DataSource source, FrictionKind kind,
                  std::optional<int> severity = std::nullopt,
                  std::optional<int> retryCount = std::nullopt);

    // "override": Taban sınıftaki sanal fonksiyonu ezdiğimizi derleyiciye söyler.
    // İmza yanlış yazılırsa (örn. const unutulursa) derleme hatası alırız;
    // override olmadan sessizce YENİ bir fonksiyon tanımlanmış olurdu.
    EventType type() const override { return EventType::Friction; }
    double estimatedLostMinutes(const Assumptions& assumptions) const override;

    FrictionKind kind() const { return kind_; }
    std::optional<int> severity() const { return severity_; }
    std::optional<int> retryCount() const { return retryCount_; }

private:
    FrictionKind kind_;
    std::optional<int> severity_;
    std::optional<int> retryCount_;
};

} // namespace apppulse::domain
