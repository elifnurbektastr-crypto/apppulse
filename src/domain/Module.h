#pragma once
// -----------------------------------------------------------------------------
// Module - uygulamanın bir bölümü (örn. ERP'nin "Stok" modülü)
// -----------------------------------------------------------------------------
// Analizin temel birimi: Beklenen süreler (baseline) "modül + iş türü"
// düzeyinde tutulur, sorunlar (Issue) modüle aittir ve raporlar modül
// düzeyindedir (KVKK, Karar 7: kişi düzeyinde rapor yok).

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

private:
    std::optional<std::int64_t> id_;
    std::int64_t applicationId_;
    std::string name_;
};

} // namespace apppulse::domain
