#pragma once
// -----------------------------------------------------------------------------
// Application - kurumun ölçülen yazılımı (örn. "ERP")
// -----------------------------------------------------------------------------
// investmentCost: Yazılıma yapılmış tek seferlik yatırım (TL). İSTEĞE BAĞLI.
//   Girilmişse rapor "yatırım sızıntısı"nı gösterir: yıllık kayıp / yatırım
//   (Bölüm 7.6, İş birimi 5). Girilmemişse gösterge gizlenir; uydurma bir
//   yatırım tutarı varsaymıyoruz. Bu yüzden std::optional<double>.

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::domain {

class Application {
public:
    Application(std::int64_t organizationId, std::string name,
                std::optional<double> investmentCost = std::nullopt);

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    std::int64_t organizationId() const { return organizationId_; }
    const std::string& name() const { return name_; }

    std::optional<double> investmentCost() const { return investmentCost_; }
    // Boş optional ile "yatırım bilinmiyor"a döndürülebilir. Doluysa >= 0.
    void setInvestmentCost(std::optional<double> cost);

private:
    std::optional<std::int64_t> id_;
    std::int64_t organizationId_;
    std::string name_;
    std::optional<double> investmentCost_;
};

} // namespace apppulse::domain
