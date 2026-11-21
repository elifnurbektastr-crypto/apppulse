#pragma once
// -----------------------------------------------------------------------------
// IBaselineCalculator - "Bu iş normalde kaç dakika sürer?" sorusunun STRATEJİ arayüzü
// -----------------------------------------------------------------------------
// HOCANIN SORUSU: "Strategy desenini neden burada kullandın?" (Karar 9)
//   Beklenen süreyi belirlemenin birden fazla geçerli yolu var:
//     - ManualBaselineCalculator: yöneticinin girdiği değer
//     - MedianBaselineCalculator: geçmiş hatasız denemelerin medyanı
//   Kayıp hesabını yapan kod hangisinin kullanıldığını bilmek zorunda değil;
//   sadece "beklenen süre" ister. Yeni bir yöntem (örn. "son 30 günün medyanı")
//   eklemek, mevcut kodu değiştirmeden yeni bir sınıf yazmak demektir.
//   Alternatif: Tek bir fonksiyonda if (yontem == MANUEL) ... else ... Her yeni
//   yöntem o fonksiyonu büyütür ve her yöntem ayrı test edilemezdi.
//
// Neden domain'de değil de application'da? Bu bir iş HESAPLAMASIDIR ve
// varsayımlara/istatistiğe bağlıdır. Domain'de yalnızca veri ve temel kurallar
// var; hesaplama stratejileri application katmanına aittir.

#include "domain/Assumptions.h"
#include "domain/TaskAttempt.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::application {

class IBaselineCalculator {
public:
    virtual ~IBaselineCalculator() = default;

    // Bu modül + iş türü için beklenen süre (dakika, > 0). Belirlenemiyorsa boş:
    // bu durumda kayıp hesabı yedek tahmine geçer.
    // 'attempts': modülün denemeleri (medyan bunlardan hesaplanır; manuel yöntem kullanmaz).
    virtual std::optional<double> expectedMinutes(std::int64_t moduleId, const std::string& taskType,
                                                  const std::vector<domain::TaskAttempt>& attempts,
                                                  const domain::Assumptions& assumptions) const = 0;
};

} // namespace apppulse::application
