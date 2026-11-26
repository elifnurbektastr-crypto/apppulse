#pragma once
// -----------------------------------------------------------------------------
// Organization - ürünü kullanan kurum (örn. "Demo Lojistik A.Ş.")
// -----------------------------------------------------------------------------
// Yapı ağacı:  Organization 1──* Application 1──* Module 1──* TaskAttempt
// Ürün tek bir şirkete özel değil (Bölüm 1); her veri bir kuruma bağlıdır ve
// varsayımlar (saatlik maliyet vb.) kurum başınadır.
//
// Organization, Application ve Module'de aynı id/setId kodu tekrar ediyor.
// Neden ortak bir "Entity" taban sınıfı yok? Kalıtımı yalnızca gerçek bir
// DAVRANIŞ farkı olduğunda kullanıyoruz (Karar 2: yalnızca UsageEvent altında).
// Sırf birkaç satırı paylaşmak için kalıtım, sınıflar arasında anlamsız bir
// "bir tür ...dır" ilişkisi kurardı. Küçük tekrar, yanlış soyutlamadan ucuzdur.

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::domain {

class Organization {
public:
    explicit Organization(std::string name);

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    const std::string& name() const { return name_; }

    // Tampon 21c: Simüle veri mi (demo, SIMULE_VERI.txt işaretli içe aktarma)? Panel etiketi için.
    bool simulated() const { return simulated_; }
    void setSimulated(bool simulated) { simulated_ = simulated; }

private:
    std::optional<std::int64_t> id_;
    std::string name_;
    bool simulated_ = false;
};

} // namespace apppulse::domain
