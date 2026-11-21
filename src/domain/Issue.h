#pragma once
// -----------------------------------------------------------------------------
// Issue - bir modüldeki tanımlanmış sorun (örn. "Stok kaydında zaman aşımı")
// -----------------------------------------------------------------------------
// Olaylar (UsageEvent) issueId ile bir soruna bağlanır; böylece kayıp dakikalar
// ve TL, sorun bazında toplanabilir ve "en pahalı 3 sorun" sıralanabilir.
//
// Giderilebilir oran: Sorun çözülürse kaybın ne kadarı ortadan kalkar? (0-1)
//   remediableRatio      beklenen senaryo  (varsayılan 0,5)
//   remediableRatioLow   kötümser senaryo  (varsayılan 0,3)
//   remediableRatioHigh  iyimser senaryo   (varsayılan 0,7)
// Kural: low <= ratio <= high. Bu üç değer BİRLİKTE değiştirilir (tek setter).
//   Neden? Ayrı setter'larda, aralığı kaydırırken ara adımda kural geçici
//   olarak bozulurdu. Örn. (0.3, 0.5, 0.7) -> (0.8, 0.9, 1.0) geçişinde önce
//   low'u 0.8 yapmak "low > ratio" hatası verirdi; kullanıcı doğru sırayı
//   düşünmek zorunda kalırdı. Tek seferde vermek bu sorunu ortadan kaldırır.
//
// Kök neden (RootCause) alanı şemada olduğu için şimdi var; nedene göre öneri
// üretimi İş birimi 2'de ImprovementPlanner'a eklenecek.

#include "domain/Enums.h"

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::domain {

class Issue {
public:
    static constexpr double kDefaultRemediableRatio     = 0.5;
    static constexpr double kDefaultRemediableRatioLow  = 0.3;
    static constexpr double kDefaultRemediableRatioHigh = 0.7;

    // category: serbest metin sınıflandırma (örn. "performans", "veri girişi").
    // Diğer alanlar varsayılanla başlar: çözüm maliyeti 0, durum ACIK.
    Issue(std::int64_t moduleId, std::string title, std::string category,
          RootCause rootCause = RootCause::TeknikHata);

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    std::int64_t moduleId() const { return moduleId_; }
    const std::string& title() const { return title_; }
    const std::string& category() const { return category_; }

    RootCause rootCause() const { return rootCause_; }
    void setRootCause(RootCause rootCause) { rootCause_ = rootCause; }

    IssueStatus status() const { return status_; }
    void setStatus(IssueStatus status) { status_ = status; }

    // Çözümün tahmini maliyeti (TL), >= 0. Net fayda ve geri ödeme bunu kullanır.
    double solutionCost() const { return solutionCost_; }
    void setSolutionCost(double cost);

    double remediableRatio() const { return remediableRatio_; }
    double remediableRatioLow() const { return remediableRatioLow_; }
    double remediableRatioHigh() const { return remediableRatioHigh_; }

    // Her biri 0-1 arasında ve low <= expected <= high olmalı; değilse
    // DomainError, ve üç değerden hiçbiri değişmez.
    void setRemediableRatios(double low, double expected, double high);

    // setRootCause ve setStatus neden doğrulama yapmıyor? Parametreleri enum
    // class; geçersiz bir değer zaten derlenmez. Tip sistemi kuralı bizim yerimize
    // uyguluyor.

private:
    std::optional<std::int64_t> id_;
    std::int64_t moduleId_;
    std::string title_;
    std::string category_;
    RootCause rootCause_;
    IssueStatus status_ = IssueStatus::Acik;
    double solutionCost_ = 0.0;
    double remediableRatio_ = kDefaultRemediableRatio;
    double remediableRatioLow_ = kDefaultRemediableRatioLow;
    double remediableRatioHigh_ = kDefaultRemediableRatioHigh;
};

} // namespace apppulse::domain
