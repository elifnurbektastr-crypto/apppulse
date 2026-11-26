#pragma once
// -----------------------------------------------------------------------------
// BudgetPlanner - Bütçe kısıtlı düzeltme seçimi (Tampon 20b)
// -----------------------------------------------------------------------------
// Soru: "Bütçem B TL. Hangi düzeltmeleri yapmalıyım?" Cevap: toplam çözüm maliyeti B'yi aşmayan
// ve ilk yıl net fayda TOPLAMINI en yükselten sorun kümesi (0/1 sırt çantası problemi).
//
// Neden net faydaya göre sıralayıp sırayla almak (açgözlü) yetmez? Pahalı ama tek başına en
// faydalı kalem bütçeyi doldurup, birlikte daha çok kazandıran iki ucuz kalemi dışarıda bırakabilir.
//
// Yöntem: Net faydası artı olan aday ≤ 20 ise bütün kombinasyonlar denenir (2^20 ≈ 1 milyon,
// anında): sonuç KESİN. Daha fazlaysa maliyetler 1.000 TL'ye yukarı yuvarlanarak dinamik
// programlama: bütçe asla aşılmaz ama sonuç en iyiden biraz geride kalabilir (approximate = true).
// Net faydası 0 ya da eksi olan düzeltme hiçbir zaman seçilmez (toplamı yalnızca düşürür).

#include "application/DashboardService.h"

#include <cstdint>
#include <vector>

namespace apppulse::application {

struct BudgetSelection {
    std::vector<std::int64_t> issueIds;   // seçilen sorunlar (verilen satır sırasıyla)
    double costTl = 0.0;                  // toplam çözüm maliyeti
    double annualSavingsTl = 0.0;         // beklenen yıllık tasarruf toplamı
    ScenarioValues netBenefitTl;          // ilk yıl net fayda toplamı (kötümser / beklenen / iyimser)
    bool withinBudget = true;
};

struct BudgetPlan {
    BudgetSelection best;
    bool approximate = false;   // aday > 20: yaklaşık yöntem kullanıldı
    int candidateCount = 0;     // net faydası artı ve tek başına bütçeye sığan sorun sayısı
};

constexpr int kExactBudgetCandidateLimit = 20;

// Verilen sorunların toplamları (panelde elle seçim için; en iyi plan da aynı fonksiyonla toplanır).
BudgetSelection evaluateSelection(const std::vector<DashboardRow>& rows, const std::vector<std::int64_t>& issueIds,
                                  double budgetTl);

BudgetPlan planWithinBudget(const std::vector<DashboardRow>& rows, double budgetTl);

} // namespace apppulse::application
