#ifndef GAME_HPP
#define GAME_HPP

#include "models.hpp"
#include <vector>
#include <map>
#include <set>
#include <string>
#include <cstddef>

// ============================================================================
// Phase 5: Game-Theoretic Task Allocation (Person A)
// ============================================================================

// FR5.1: Satellite strategy representation
// A strategy is the set of task IDs selected by a satellite.
using Strategy = std::vector<int>;
using StrategyProfile = std::vector<Strategy>;

// Strategy feasibility check: verifies capability, energy, storage, and EDF schedule.
bool is_valid_strategy(const Satellite& sat, const Strategy& strategy, const Instance& instance);

// FR5.3: Task conflict resolution rules when multiple satellites claim the same task.
enum class ConflictRule {
    PRIORITY_SAT_ID,      // Lower satellite ID wins the task
    HIGHEST_EFFICIENCY,   // Higher value/energy ratio wins the task (tie broken by lower sat ID)
    REJECT_ALL            // Contested tasks are rejected (no satellite gets the task)
};

// Outcome of applying task conflict resolution rules across a strategy profile
struct ConflictOutcome {
    std::map<int, int> winner_by_task;           // task_id -> winning satellite id (-1 if unassigned/rejected)
    std::vector<std::vector<int>> awarded_tasks; // sat_index -> list of task IDs awarded
    std::set<int> contested_tasks;               // task IDs claimed by more than one satellite
};

// Resolves conflicts across the strategy profile
ConflictOutcome resolve_conflicts(
    const Instance& instance,
    const StrategyProfile& profile,
    ConflictRule rule = ConflictRule::PRIORITY_SAT_ID
);

// FR5.2: Utility definitions
enum class UtilityModel {
    MARGINAL_CONTRIBUTION, // U_i = TotalValue(s_i, s_{-i}) - TotalValue(empty, s_{-i})
    PAYOFF_WON_TASKS       // U_i = sum of values of tasks won by satellite i under conflict rules
};

// Computes the utility of satellite `sat_index` given the current strategy profile
double compute_utility(
    const Instance& instance,
    std::size_t sat_index,
    const StrategyProfile& profile,
    UtilityModel model = UtilityModel::MARGINAL_CONTRIBUTION,
    ConflictRule rule = ConflictRule::PRIORITY_SAT_ID
);

// FR5.4: Best-response updates
// Computes the best-response strategy for satellite `sat_index` given fixed strategies of others
Strategy best_response(
    const Instance& instance,
    std::size_t sat_index,
    const StrategyProfile& profile,
    UtilityModel model = UtilityModel::MARGINAL_CONTRIBUTION,
    ConflictRule rule = ConflictRule::PRIORITY_SAT_ID
);

// FR5.6: Equilibrium verification
struct EquilibriumCheckResult {
    bool is_equilibrium = true;
    int violating_satellite = -1;
    double current_utility = 0.0;
    double best_deviation_utility = 0.0;
    double max_gain = 0.0;
    Strategy profitable_deviation;
};

// Verifies whether any satellite has a profitable unilateral deviation
EquilibriumCheckResult verify_equilibrium(
    const Instance& instance,
    const StrategyProfile& profile,
    UtilityModel model = UtilityModel::MARGINAL_CONTRIBUTION,
    ConflictRule rule = ConflictRule::PRIORITY_SAT_ID
);

bool is_nash_equilibrium(
    const Instance& instance,
    const StrategyProfile& profile,
    UtilityModel model = UtilityModel::MARGINAL_CONTRIBUTION,
    ConflictRule rule = ConflictRule::PRIORITY_SAT_ID
);

// FR5.5: Convergence configuration
struct GameConfig {
    int max_iterations = 100;
    UtilityModel utility_model = UtilityModel::MARGINAL_CONTRIBUTION;
    ConflictRule conflict_rule = ConflictRule::PRIORITY_SAT_ID;
};

// Main game-theoretic solver
Result solve_game(const Instance& instance, const GameConfig& config = GameConfig{});

#endif
