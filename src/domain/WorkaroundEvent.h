#pragma once
// -----------------------------------------------------------------------------
// WorkaroundEvent - kaçış olayı: çalışan sistemi bırakıp başka araca geçti
// -----------------------------------------------------------------------------
// Örnek (Bölüm 3): 3 hatadan sonra çalışan Excel'e geçer ve işi 20 dakikada bitirir.
//   WorkaroundEvent(zaman, CALISAN_BILDIRIMI, "Excel", 20.0)
//
// Kaynaklar: Ajan kullanılıyorsa kurallarda tanımlı kaçış aracına geçiş ölçülür (Tampon 18,
// docs/AJAN.md). Ajan yoksa sistem kaçışı kendiliğinden göremez (Bölüm 3): Şüpheli
// denemelerde çalışana "Bu işi başka yolla mı yaptın?" diye sorulur; cevap bu
// olay olarak CALISAN_BILDIRIMI kaynağıyla kaydedilir (güven katsayısı 0,6).
//
// Yedek kayıp tahmini = minutesSpent (başka araçta geçen süre).

#include "domain/UsageEvent.h"

#include <string>

namespace apppulse::domain {

class WorkaroundEvent final : public UsageEvent {
public:
    // altTool neden değerle (std::string) alınıyor, const std::string& ile değil?
    //   "Değerle al, sonra taşı" kalıbı: Çağıran geçici bir metin verirse
    //   ("Excel") hiç kopya olmaz, taşınır; değişken verirse tek kopya olur.
    //   const& alsaydık, alana atarken her durumda bir kopya gerekirdi.
    WorkaroundEvent(DateTime occurredAt, DataSource source,
                    std::string altTool, double minutesSpent);

    EventType type() const override { return EventType::Workaround; }

    // Parametre adı yorum içinde: Bu tahmin varsayımlara bağlı değil (ölçülen/
    // bildirilen süre). Kullanılmayan parametreye ad verseydik /W4 uyarı verirdi.
    // İmza yine de taban sınıfla aynı olmak zorunda; polimorfizmin şartı bu.
    double estimatedLostMinutes(const Assumptions& /*assumptions*/) const override;

    // const std::string& döndürür: Kopya üretmeden okuma imkânı verir.
    const std::string& altTool() const { return altTool_; }
    double minutesSpent() const { return minutesSpent_; }

private:
    std::string altTool_;
    double minutesSpent_;
};

} // namespace apppulse::domain
