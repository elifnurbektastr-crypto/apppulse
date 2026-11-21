#pragma once
// -----------------------------------------------------------------------------
// Intervention - bir sorun için UYGULANMIŞ iyileştirme kaydı (Bölüm 7.8)
// -----------------------------------------------------------------------------
// Örnek: "Barkod okuyucu hatası" için 9 Kasım'da sürücü güncellendi.
//
// Neden ayrı bir varlık? "Tahmini tasarruf ≠ gerçekleşen tasarruf." Tahmin,
// iyileştirme yapılmadan önce hesaplanır (net fayda). Gerçekleşen tasarruf ise
// ancak iyileştirmenin NE ZAMAN yapıldığı biliniyorsa ölçülebilir: Olaylar bu
// tarihe göre "önce" ve "sonra" diye ayrılır (ImpactReportService).
//
// Bir soruna birden fazla iyileştirme uygulanabilir (önce eğitim, sonra ekran
// değişikliği). Kayıtlar ölçüm gibidir: oluşturulur, sonradan değiştirilmez.

#include "domain/DateTime.h"

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::domain {

class Intervention {
public:
    Intervention(std::int64_t issueId, DateTime appliedAt, std::optional<std::string> note = std::nullopt);

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    std::int64_t issueId() const { return issueId_; }
    const DateTime& appliedAt() const { return appliedAt_; }
    const std::optional<std::string>& note() const { return note_; }

private:
    std::optional<std::int64_t> id_;
    std::int64_t issueId_;
    DateTime appliedAt_;
    std::optional<std::string> note_;
};

} // namespace apppulse::domain
