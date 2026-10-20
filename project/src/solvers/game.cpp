#include "solvers/game.hpp"
#include "feasibility.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace {

// Deterministic earliest-deadline-first schedule builder matching feasibility policy.
bool make_schedule(const Satellite& sat, const std::vector<Task>& tasks,
                   std::map<int, double>& starts) {
    std::vector<Task> ordered = tasks;
    std::stable_sort(ordered.begin(), ordered.end(),
        [](const Task& a, const Task& b) {
            if (a.deadline != b.deadline) return a.deadline < b.deadline;
            if (a.duration != b.duration) return a.duration < b.duration;
            return a.id < b.id;
        });

    double current = 0.0;
    for (const Task& task : ordered) {
        bool placed = false;
        for (const auto& window : sat.windows) {
            const double start = std::max(current, window.first);
            const double finish = start + task.duration;
            if (start <= window.second + EPS &&
                finish <= window.second + EPS &&
                finish <= task.deadline + EPS) {
                starts[task.id] = start;
                current = finish;
                placed = true;
                break;
            }
        }
        if (!placed) return false;
    }
    return true;
}

// Builds a lookup map from task ID to Task object.
std::map<int, Task> make_task_lookup(const Instance& instance) {
    std::map<int, Task> lookup;
    for (const Task& t : instance.tasks) {
        lookup[t.id] = t;
    }
    return lookup;
}

// Total value of won tasks in a conflict outcome.
double total_outcome_value(const Instance& instance, const ConflictOutcome& outcome) {
    auto lookup = make_task_lookup(instance);
    double sum = 0.0;
    for (const auto& entry : outcome.winner_by_task) {
        if (entry.second >= 0 && lookup.count(entry.first)) {
            sum += lookup[entry.first].value;
        }
    }
    return sum;
}

} // namespace

// FR5.1: Strategy Feasibility Verification
bool is_valid_strategy(const Satellite& sat, const Strategy& strategy, const Instance& instance) {
    auto lookup = make_task_lookup(instance);
    std::set<int> seen;
    std::vector<Task> tasks;
    double energy = 0.0;
    double storage = 0.0;

    for (int tid : strategy) {
        if (!lookup.count(tid)) return false;
        if (seen.count(tid)) return false; // Duplicate task within same strategy
        seen.insert(tid);

        const Task& t = lookup[tid];
        if (!can_perform(sat, t)) return false;

        energy += t.energy_cost;
        storage += t.storage_cost;
        tasks.push_back(t);
    }

    if (energy > sat.energy_budget + EPS) return false;
    if (storage > sat.storage_cap + EPS) return false;

    std::map<int, double> starts;
    return make_schedule(sat, tasks, starts);
}

// FR5.3: Task Conflict Rules
ConflictOutcome resolve_conflicts(
    const Instance& instance,
    const StrategyProfile& profile,
    ConflictRule rule
) {
    ConflictOutcome outcome;
    const std::size_t n_sats = instance.satellites.size();
    outcome.awarded_tasks.assign(n_sats, {});

    auto lookup = make_task_lookup(instance);

    // Map each task ID to all satellite indices that claimed it
    std::map<int, std::vector<std::size_t>> claimants;
    for (std::size_t s = 0; s < profile.size() && s < n_sats; ++s) {
        for (int tid : profile[s]) {
            if (lookup.count(tid)) {
                claimants[tid].push_back(s);
            }
        }
    }

    // For each task in instance, initialize winner to -1
    for (const Task& t : instance.tasks) {
        outcome.winner_by_task[t.id] = -1;
    }

    // Resolve conflicts per task
    for (const auto& entry : claimants) {
        int tid = entry.first;
        const auto& c = entry.second;
        if (c.empty()) continue;

        if (c.size() == 1) {
            std::size_t winner_idx = c[0];
            outcome.winner_by_task[tid] = instance.satellites[winner_idx].id;
            outcome.awarded_tasks[winner_idx].push_back(tid);
        } else {
            // Task has multiple claimants: conflict!
            outcome.contested_tasks.insert(tid);

            if (rule == ConflictRule::REJECT_ALL) {
                outcome.winner_by_task[tid] = -1;
            } else if (rule == ConflictRule::PRIORITY_SAT_ID) {
                // Winner is the claimant with the lowest satellite ID
                std::size_t winner_idx = c[0];
                for (std::size_t i = 1; i < c.size(); ++i) {
                    if (instance.satellites[c[i]].id < instance.satellites[winner_idx].id) {
                        winner_idx = c[i];
                    }
                }
                outcome.winner_by_task[tid] = instance.satellites[winner_idx].id;
                outcome.awarded_tasks[winner_idx].push_back(tid);
            } else if (rule == ConflictRule::HIGHEST_EFFICIENCY) {
                // Highest value/energy ratio, broken by lower satellite ID
                const Task& task = lookup[tid];
                double best_ratio = (task.energy_cost > EPS) ? (task.value / task.energy_cost) : 1e18;
                (void)best_ratio; // Tasks have uniform energy cost across sats, tie-break by sat ID
                std::size_t winner_idx = c[0];
                for (std::size_t i = 1; i < c.size(); ++i) {
                    if (instance.satellites[c[i]].id < instance.satellites[winner_idx].id) {
                        winner_idx = c[i];
                    }
                }
                outcome.winner_by_task[tid] = instance.satellites[winner_idx].id;
                outcome.awarded_tasks[winner_idx].push_back(tid);
            }
        }
    }

    return outcome;
}

// FR5.2: Utility Calculation
double compute_utility(
    const Instance& instance,
    std::size_t sat_index,
    const StrategyProfile& profile,
    UtilityModel model,
    ConflictRule rule
) {
    if (sat_index >= instance.satellites.size()) return 0.0;

    auto lookup = make_task_lookup(instance);

    if (model == UtilityModel::PAYOFF_WON_TASKS) {
        ConflictOutcome outcome = resolve_conflicts(instance, profile, rule);
        double payoff = 0.0;
        for (int tid : outcome.awarded_tasks[sat_index]) {
            if (lookup.count(tid)) {
                payoff += lookup[tid].value;
            }
        }
        return payoff;
    }

    // Default: MARGINAL_CONTRIBUTION
    // U_i = TotalValue(s_i, s_{-i}) - TotalValue(empty, s_{-i})
    ConflictOutcome outcome_with = resolve_conflicts(instance, profile, rule);
    double val_with = total_outcome_value(instance, outcome_with);

    StrategyProfile profile_without = profile;
    profile_without[sat_index].clear();
    ConflictOutcome outcome_without = resolve_conflicts(instance, profile_without, rule);
    double val_without = total_outcome_value(instance, outcome_without);

    return std::max(0.0, val_with - val_without);
}

// FR5.4: Best-Response Updates
Strategy best_response(
    const Instance& instance,
    std::size_t sat_index,
    const StrategyProfile& profile,
    UtilityModel model,
    ConflictRule rule
) {
    if (sat_index >= instance.satellites.size()) return {};

    const Satellite& sat = instance.satellites[sat_index];

    // Determine tasks won by other satellites when satellite `sat_index` chooses empty
    StrategyProfile profile_without = profile;
    profile_without[sat_index].clear();
    ConflictOutcome outcome_without = resolve_conflicts(instance, profile_without, rule);

    std::vector<Task> candidates;
    for (const Task& t : instance.tasks) {
        if (!can_perform(sat, t)) continue;

        if (model == UtilityModel::MARGINAL_CONTRIBUTION) {
            // Under marginal contribution, tasks already won by other satellites yield zero marginal utility.
            if (outcome_without.winner_by_task.count(t.id) &&
                outcome_without.winner_by_task.at(t.id) >= 0) {
                continue;
            }
            candidates.push_back(t);
        } else {
            // PAYOFF_WON_TASKS: can consider task if sat_index would win against claimants in profile_without
            int other_winner = outcome_without.winner_by_task.count(t.id) ?
                               outcome_without.winner_by_task.at(t.id) : -1;
            if (other_winner >= 0 && rule == ConflictRule::PRIORITY_SAT_ID && other_winner < sat.id) {
                // Higher priority satellite already claims it and wins
                continue;
            }
            candidates.push_back(t);
        }
    }

    // Find the subset of candidates that maximizes utility subject to feasibility
    Strategy best_strat;
    double best_val = 0.0;

    if (candidates.size() <= 16) {
        // Exact branch-and-bound search for small candidate sizes
        std::stable_sort(candidates.begin(), candidates.end(), [](const Task& a, const Task& b) {
            if (a.value != b.value) return a.value > b.value;
            return a.id < b.id;
        });

        std::vector<double> suffix(candidates.size() + 1, 0.0);
        for (std::size_t i = candidates.size(); i > 0; --i) {
            suffix[i - 1] = suffix[i] + candidates[i - 1].value;
        }

        std::vector<Task> cur;
        double cur_energy = 0.0;
        double cur_storage = 0.0;

        const auto search = [&](const auto& self, std::size_t idx, double cur_val) -> void {
            if (cur_val + suffix[idx] <= best_val + EPS) return;
            if (idx == candidates.size()) {
                if (cur_val > best_val + EPS) {
                    std::map<int, double> starts;
                    if (make_schedule(sat, cur, starts)) {
                        best_val = cur_val;
                        best_strat.clear();
                        for (const Task& t : cur) best_strat.push_back(t.id);
                    }
                }
                return;
            }

            const Task& t = candidates[idx];
            // Branch 1: Try adding task t if budget allows
            if (cur_energy + t.energy_cost <= sat.energy_budget + EPS &&
                cur_storage + t.storage_cost <= sat.storage_cap + EPS) {
                cur.push_back(t);
                // Preliminary EDF check
                std::map<int, double> starts;
                if (make_schedule(sat, cur, starts)) {
                    cur_energy += t.energy_cost;
                    cur_storage += t.storage_cost;
                    self(self, idx + 1, cur_val + t.value);
                    cur_energy -= t.energy_cost;
                    cur_storage -= t.storage_cost;
                }
                cur.pop_back();
            }

            // Branch 2: Skip task t
            self(self, idx + 1, cur_val);
        };

        search(search, 0, 0.0);
    } else {
        // Greedy knapsack + EDF heuristic + local search for larger candidate sets
        std::vector<Task> sorted = candidates;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Task& a, const Task& b) {
            double ra = (a.energy_cost > EPS) ? (a.value / a.energy_cost) : 1e18;
            double rb = (b.energy_cost > EPS) ? (b.value / b.energy_cost) : 1e18;
            if (ra != rb) return ra > rb;
            if (a.value != b.value) return a.value > b.value;
            return a.id < b.id;
        });

        std::vector<Task> assigned;
        for (const Task& t : sorted) {
            if (can_add(sat, assigned, t)) {
                assigned.push_back(t);
            }
        }

        for (const Task& t : assigned) {
            best_strat.push_back(t.id);
        }

        // Local 1-swap improvement
        for (std::size_t i = 0; i < assigned.size(); ++i) {
            for (const Task& cand : sorted) {
                if (std::find(best_strat.begin(), best_strat.end(), cand.id) != best_strat.end()) {
                    continue;
                }
                if (cand.value > assigned[i].value + EPS) {
                    std::vector<Task> trial = assigned;
                    trial[i] = cand;
                    double e = 0.0, st = 0.0;
                    for (const Task& tr : trial) { e += tr.energy_cost; st += tr.storage_cost; }
                    if (e <= sat.energy_budget + EPS && st <= sat.storage_cap + EPS) {
                        std::map<int, double> starts;
                        if (make_schedule(sat, trial, starts)) {
                            assigned = trial;
                            best_strat.clear();
                            for (const Task& tr : assigned) best_strat.push_back(tr.id);
                            break;
                        }
                    }
                }
            }
        }
    }

    // Tie-breaking: only deviate if the new strategy strictly improves utility over current strategy
    StrategyProfile test_prof = profile;
    test_prof[sat_index] = best_strat;
    double u_best = compute_utility(instance, sat_index, test_prof, model, rule);
    double u_curr = compute_utility(instance, sat_index, profile, model, rule);

    if (u_best > u_curr + EPS) {
        return best_strat;
    }
    return profile[sat_index];
}

// FR5.6: Equilibrium Verification
EquilibriumCheckResult verify_equilibrium(
    const Instance& instance,
    const StrategyProfile& profile,
    UtilityModel model,
    ConflictRule rule
) {
    EquilibriumCheckResult result;
    result.is_equilibrium = true;
    result.violating_satellite = -1;
    result.max_gain = 0.0;

    for (std::size_t i = 0; i < instance.satellites.size(); ++i) {
        double cur_u = compute_utility(instance, i, profile, model, rule);
        Strategy best = best_response(instance, i, profile, model, rule);

        StrategyProfile test_prof = profile;
        test_prof[i] = best;
        double best_u = compute_utility(instance, i, test_prof, model, rule);

        if (best_u > cur_u + EPS) {
            result.is_equilibrium = false;
            result.violating_satellite = static_cast<int>(i);
            result.current_utility = cur_u;
            result.best_deviation_utility = best_u;
            result.max_gain = best_u - cur_u;
            result.profitable_deviation = best;
            return result;
        }
    }

    return result;
}

bool is_nash_equilibrium(
    const Instance& instance,
    const StrategyProfile& profile,
    UtilityModel model,
    ConflictRule rule
) {
    return verify_equilibrium(instance, profile, model, rule).is_equilibrium;
}

// FR5.5: Solver and Convergence Condition
Result solve_game(const Instance& instance, const GameConfig& config) {
    const auto begin = std::chrono::steady_clock::now();
    Result result;

    const std::size_t n_sats = instance.satellites.size();
    if (instance.tasks.empty() || n_sats == 0) {
        result.energy_used.assign(n_sats, 0.0);
        result.storage_used.assign(n_sats, 0.0);
        const auto end = std::chrono::steady_clock::now();
        result.runtime_ms = std::chrono::duration<double, std::milli>(end - begin).count();
        result.extra["iterations"] = 0.0;
        result.extra["converged"] = 1.0;
        result.extra["equilibrium"] = 1.0;
        return result;
    }

    // Initialize all satellites with empty strategies
    StrategyProfile profile(n_sats);

    int iterations = 0;
    bool converged = false;

    // Gauss-Seidel best response dynamics
    while (iterations < config.max_iterations) {
        iterations++;
        bool any_changed = false;

        for (std::size_t i = 0; i < n_sats; ++i) {
            Strategy next_s = best_response(instance, i, profile, config.utility_model, config.conflict_rule);

            StrategyProfile trial_prof = profile;
            trial_prof[i] = next_s;

            double cur_u = compute_utility(instance, i, profile, config.utility_model, config.conflict_rule);
            double next_u = compute_utility(instance, i, trial_prof, config.utility_model, config.conflict_rule);

            if (next_u > cur_u + EPS) {
                profile[i] = next_s;
                any_changed = true;
            }
        }

        // FR5.5: Convergence condition (no satellite can improve its utility)
        if (!any_changed) {
            converged = true;
            break;
        }
    }

    // Final conflict resolution on the converged strategy profile
    ConflictOutcome outcome = resolve_conflicts(instance, profile, config.conflict_rule);

    result.energy_used.assign(n_sats, 0.0);
    result.storage_used.assign(n_sats, 0.0);
    auto lookup = make_task_lookup(instance);

    // Build schedules for awarded tasks on each satellite
    for (std::size_t s = 0; s < n_sats; ++s) {
        std::vector<Task> sat_tasks;
        for (int tid : outcome.awarded_tasks[s]) {
            if (lookup.count(tid)) sat_tasks.push_back(lookup[tid]);
        }

        std::map<int, double> starts;
        make_schedule(instance.satellites[s], sat_tasks, starts);

        for (const Task& task : sat_tasks) {
            result.assignment[task.id] = instance.satellites[s].id;
            result.start_time[task.id] = starts[task.id];
            result.total_value += task.value;
            result.energy_used[s] += task.energy_cost;
            result.storage_used[s] += task.storage_cost;
            result.value_history.push_back(result.total_value);
        }
    }

    const auto end = std::chrono::steady_clock::now();
    result.runtime_ms = std::chrono::duration<double, std::milli>(end - begin).count();

    // Record game-theoretic convergence metadata
    result.extra["iterations"] = static_cast<double>(iterations);
    result.extra["converged"] = converged ? 1.0 : 0.0;
    result.extra["equilibrium"] = is_nash_equilibrium(instance, profile, config.utility_model, config.conflict_rule) ? 1.0 : 0.0;

    return result;
}
