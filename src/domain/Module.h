#pragma once
// -----------------------------------------------------------------------------
// Module - uygulamanın bir bölümü (örn. ERP'nin "Stok" modülü)
// -----------------------------------------------------------------------------
// Analizin temel birimi: Beklenen süreler (baseline) "modül + iş türü"
// düzeyinde tutulur, sorunlar (Issue) modüle aittir ve raporlar modül
// düzeyindedir (KVKK, Karar 7: kişi düzeyinde rapor yok).
//
// annualAttemptVolume (Tampon 14b, İSTEĞE BAĞLI): Modülde yılda kaç iş yapıldığı (ERP
// raporlarından). Girilirse kaybı yıla çevirmede verinin tahmininden önce gelir; boş =
// bilinmiyor. Varsa pozitif olmalı (0 iş yapılan bir modülün yıllık kaybı anlamsız).

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::domain {

class Module {
public:
    Module(std::int64_t applicationId, std::string name);

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    std::int64_t applicationId() const { return applicationId_; }
    const std::string& name() const { return name_; }

    std::optional<double> annualAttemptVolume() const { return annualAttemptVolume_; }
    void setAnnualAttemptVolume(std::optional<double> volume);

private:
    std::optional<std::int64_t> id_;
    std::int64_t applicationId_;
    std::string name_;
    std::optional<double> annualAttemptVolume_;
};

} // namespace apppulse::domain
