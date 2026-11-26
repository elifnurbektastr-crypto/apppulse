#include "application/BudgetPlanner.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace apppulse::application {

namespace {

constexpr double kApproximateStepTl = 1'000.0;
constexpr double kEpsilon = 1e-9;

} // namespace

BudgetSelection evaluateSelection(const std::vector<DashboardRow>& rows, const std::vector<std::int64_t>& issueIds,
                                  double budgetTl)
{
    BudgetSelection selection;
    for (const DashboardRow& row : rows) {
        if (std::find(issueIds.begin(), issueIds.end(), row.item.issueId) == issueIds.end()) {
            continue;
        }
        selection.issueIds.push_back(row.item.issueId);
        selection.costTl += row.item.solutionCostTl;
        selection.annualSavingsTl += row.item.expectedAnnualSavingsTl;
        selection.netBenefitTl.pessimistic += row.netBenefitTl.pessimistic;
        selection.netBenefitTl.expected += row.netBenefitTl.expected;
        selection.netBenefitTl.optimistic += row.netBenefitTl.optimistic;
    }
    selection.withinBudget = selection.costTl <= budgetTl + kEpsilon;
    return selection;
}

BudgetPlan planWithinBudget(const std::vector<DashboardRow>& rows, double budgetTl)
{
    std::vector<const DashboardRow*> candidates;
    for (const DashboardRow& row : rows) {
        if (row.netBenefitTl.expected > 0.0 && row.item.solutionCostTl <= budgetTl + kEpsilon) {
            candidates.push_back(&row);
        }
    }
    BudgetPlan plan;
    plan.candidateCount = static_cast<int>(candidates.size());
    const std::size_t n = candidates.size();
    std::vector<std::int64_t> chosen;

    if (n <= static_cast<std::size_t>(kExactBudgetCandidateLimit)) {
        // Bütün alt kümeler. Eşitlikte daha UCUZ küme (aynı fayda, daha az para), sonra daha az kalem.
        double bestNet = 0.0;
        double bestCost = 0.0;
        int bestCount = 0;
        std::uint32_t bestMask = 0;
        for (std::uint32_t mask = 1; mask < (1u << n); ++mask) {
            double cost = 0.0;
            double net = 0.0;
            int count = 0;
            for (std::size_t i = 0; i < n; ++i) {
                if (mask & (1u << i)) {
                    cost += candidates[i]->item.solutionCostTl;
                    net += candidates[i]->netBenefitTl.expected;
                    ++count;
                }
            }
            if (cost > budgetTl + kEpsilon) {
                continue;
            }
            const bool better = net > bestNet + kEpsilon
                             || (std::abs(net - bestNet) <= kEpsilon
                                 && (cost < bestCost - kEpsilon
                                     || (std::abs(cost - bestCost) <= kEpsilon && count < bestCount)));
            if (better) {
                bestNet = net;
                bestCost = cost;
                bestCount = count;
                bestMask = mask;
            }
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (bestMask & (1u << i)) {
                chosen.push_back(candidates[i]->item.issueId);
            }
        }
    } else {
        // Yaklaşık: maliyet 1.000 TL'ye YUKARI yuvarlanır -> seçim gerçek bütçeyi asla aşmaz.
        plan.approximate = true;
        const auto capacity = static_cast<std::size_t>(std::floor(budgetTl / kApproximateStepTl + kEpsilon));
        std::vector<std::size_t> weight(n);
        for (std::size_t i = 0; i < n; ++i) {
            weight[i] = static_cast<std::size_t>(
                std::ceil(candidates[i]->item.solutionCostTl / kApproximateStepTl - kEpsilon));
        }
        // best[i][c]: ilk i adayla, c birim kapasitede en yüksek net fayda.
        std::vector<std::vector<double>> best(n + 1, std::vector<double>(capacity + 1, 0.0));
        for (std::size_t i = 1; i <= n; ++i) {
            for (std::size_t c = 0; c <= capacity; ++c) {
                best[i][c] = best[i - 1][c];
                if (weight[i - 1] <= c) {
                    best[i][c] = std::max(best[i][c],
                                          best[i - 1][c - weight[i - 1]] + candidates[i - 1]->netBenefitTl.expected);
                }
            }
        }
        std::size_t c = capacity;
        for (std::size_t i = n; i >= 1; --i) {
            if (best[i][c] != best[i - 1][c]) {
                chosen.push_back(candidates[i - 1]->item.issueId);
                c -= weight[i - 1];
            }
        }
    }
    plan.best = evaluateSelection(rows, chosen, budgetTl);
    return plan;
}

} // namespace apppulse::application
