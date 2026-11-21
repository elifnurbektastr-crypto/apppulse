#pragma once
// -----------------------------------------------------------------------------
// ScenarioAnalyzer - duyarlılık analizi: kötümser / beklenen / iyimser (İş birimi 3)
// -----------------------------------------------------------------------------
// Neden? (Karar 10, Bölüm 7.5) Güven katsayıları ve giderilebilir oranlar ölçüm
// değil TAHMİNDİR. Net faydayı tek bir kesin rakam olarak göstermek yanıltıcı
// olurdu; bunun yerine bir ARALIK gösterilir:
//
//   Senaryo     Güven katsayıları          Giderilebilir oran
//   Kötümser    her kaynak − delta         remediable_ratio_low
//   Beklenen    olduğu gibi                remediable_ratio
//   İyimser     her kaynak + delta         remediable_ratio_high
//   (katsayılar 0-1 aralığına sıkıştırılır; delta varsayılan 0,1)
//
//   net fayda(s) = yıllık ağırlıklı kayıp(s) × oran(s) − çözüm maliyeti
//
// Nasıl? Ağırlıklı kayıp her kayıp payının KENDİ veri kaynağına bağlı. Bu
// yüzden analiz, katsayıları değiştirilmiş varsayımlarla YENİDEN çalıştırılır
// (AnalyticsService). Rakamlar saklanmadığı için bu doğal ve tutarlı.
// Beklenen senaryonun raporu dışarıdan verilir (zaten hesaplanmış); yalnızca
// kötümser ve iyimser yeniden hesaplanır.
//
// YORUM SINIRI (onaylanan karar 5; docs/VARSAYIMLAR.md, Bölüm 8): Kötümser senaryo düşük katsayıyı ve düşük
// oranı AYNI ANDA varsayar; bu bir "kötü durum sınırı"dır, olasılık değildir.
// Gerçekleşme olasılığı hesaplanmaz (bunun için örn. Monte Carlo gerekirdi).
//
// Sıralamayı DEĞİŞTİRMEZ (karar 1): Öncelik beklenen senaryoya göredir;
// senaryolar her satıra bilgi ve "sağlamlık" etiketi olarak eklenir.

#include "application/AnalyticsService.h"
#include "application/ModuleLossReport.h"
#include "application/Payback.h"
#include "domain/Assumptions.h"
#include "domain/Issue.h"

#include <cstdint>
#include <string>
#include <vector>

namespace apppulse::application {

enum class Scenario { Pessimistic, Expected, Optimistic };

// Bir büyüklüğün üç senaryodaki değeri.
struct ScenarioValues {
    double pessimistic = 0.0;
    double expected = 0.0;
    double optimistic = 0.0;
};

// Yöneticiye aralığın ne anlama geldiğini tek kelimeyle söyleyen etiket (karar 2).
enum class Robustness {
    Robust,                // kötümser > 0: her senaryoda kârlı
    AssumptionDependent,   // kötümser ≤ 0 < beklenen
    OptimisticOnly,        // beklenen ≤ 0 < iyimser
    NotProfitable          // iyimser ≤ 0
};

// İş birimi 4: Geri ödeme süresinin üç senaryodaki değeri (kötümserde tasarruf
// düşük olduğu için süre UZUN).
struct ScenarioPayback {
    Payback pessimistic;
    Payback expected;
    Payback optimistic;
};

struct IssueScenarios {
    std::int64_t issueId = 0;
    ScenarioValues annualLossTl;     // yıllık güven ağırlıklı kayıp
    ScenarioValues netBenefitTl;     // ilk yıl net fayda
    Robustness robustness = Robustness::NotProfitable;
    ScenarioPayback payback;
};

struct ModuleScenarios {
    ScenarioValues totalAnnualLossTl;   // modülün toplam yıllık ağırlıklı kaybı
    std::vector<IssueScenarios> issues;
};

// --- Saf yardımcılar (ayrı ayrı test edilir) ---------------------------------------

// Senaryonun varsayımları: katsayılar ± delta, 0-1'e sıkıştırılmış. Diğer her şey aynı.
domain::Assumptions assumptionsFor(Scenario scenario, const domain::Assumptions& base);

// Senaryonun giderilebilir oranı: low / ratio / high.
double remediableRatioFor(Scenario scenario, const domain::Issue& issue);

Robustness classifyRobustness(const ScenarioValues& netBenefitTl);

// Panel ve konsol için ekran adı ("Sağlam", "Varsayıma bağlı" ...).
std::string robustnessLabel(Robustness robustness);

class ScenarioAnalyzer {
public:
    // Analiz servisine sahip değil (referans); servis bu nesneden uzun yaşamalı.
    explicit ScenarioAnalyzer(const AnalyticsService& analytics);

    // expectedReport: Beklenen varsayımlarla zaten üretilmiş modül raporu (modül ve
    // dönem bilgisi de buradan alınır). issues: Bu modülün sorunları.
    ModuleScenarios analyzeModule(const ModuleLossReport& expectedReport,
                                  const std::vector<domain::Issue>& issues,
                                  const domain::Assumptions& assumptions) const;

private:
    const AnalyticsService& analytics_;
};

} // namespace apppulse::application
