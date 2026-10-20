#include "solvers/game.hpp"
#include "feasibility.hpp"
#include "generator.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

namespace {

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "[FAIL] " << name << '\n';
        std::exit(1);
    }
    std::cout << "[PASS] " << name << '\n';
}

Satellite make_sat(int id, double energy, double storage, int cap, double w_start = 0.0, double w_end = 100.0) {
    Satellite s;
    s.id = id;
    s.energy_budget = energy;
    s.storage_cap = storage;
    s.capabilities.insert(cap);
    s.windows.push_back({w_start, w_end});
    return s;
}

Task make_task(int id, double value, double energy, double storage, int cap = 1,
               double duration = 2.0, double deadline = 100.0) {
    return Task{id, value, deadline, duration, energy, storage, cap};
}

} // namespace

int main() {
    std::cout << "--- Starting Phase 5 Game-Theoretic Algorithm Tests ---\n";

    // ------------------------------------------------------------------------
    // FR5.1: Strategy Feasibility Checks
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 10.0, 20.0, 1, 0.0, 50.0));
        inst.tasks.push_back(make_task(0, 10.0, 4.0, 5.0, 1, 5.0, 40.0));
        inst.tasks.push_back(make_task(1, 15.0, 5.0, 5.0, 1, 5.0, 40.0));
        inst.tasks.push_back(make_task(2, 20.0, 8.0, 5.0, 1, 5.0, 40.0)); // Too much energy when paired with task 0
        inst.tasks.push_back(make_task(3, 5.0, 1.0, 1.0, 2, 2.0, 40.0));  // Incapable (cap 2)

        check(is_valid_strategy(inst.satellites[0], {0, 1}, inst), "FR5.1: Valid multi-task strategy");
        check(is_valid_strategy(inst.satellites[0], {}, inst), "FR5.1: Empty strategy is valid");
        check(!is_valid_strategy(inst.satellites[0], {3}, inst), "FR5.1: Rejects missing capability");
        check(!is_valid_strategy(inst.satellites[0], {0, 2}, inst), "FR5.1: Rejects energy budget violation");
        check(!is_valid_strategy(inst.satellites[0], {0, 0}, inst), "FR5.1: Rejects duplicate tasks in strategy");

        // Deadline / time window violation
        Task late_task = make_task(4, 5.0, 1.0, 1.0, 1, 30.0, 20.0);
        inst.tasks.push_back(late_task);
        check(!is_valid_strategy(inst.satellites[0], {4}, inst), "FR5.1: Rejects deadline violation");
    }

    // ------------------------------------------------------------------------
    // FR5.3: Task Conflict Rules
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 10.0, 10.0, 1));
        inst.satellites.push_back(make_sat(1, 10.0, 10.0, 1));
        inst.tasks.push_back(make_task(0, 50.0, 2.0, 2.0, 1));
        inst.tasks.push_back(make_task(1, 30.0, 2.0, 2.0, 1));

        // Both claim task 0. Satellite 1 also claims uncontested task 1.
        StrategyProfile profile = {{0}, {0, 1}};

        // Conflict rule: PRIORITY_SAT_ID (sat 0 wins task 0)
        ConflictOutcome out_priority = resolve_conflicts(inst, profile, ConflictRule::PRIORITY_SAT_ID);
        check(out_priority.contested_tasks.count(0) == 1, "FR5.3: Task 0 detected as contested");
        check(out_priority.winner_by_task[0] == 0, "FR5.3: Sat 0 wins task 0 by satellite ID priority");
        check(out_priority.winner_by_task[1] == 1, "FR5.3: Uncontested task 1 awarded to Sat 1");
        check(out_priority.awarded_tasks[0].size() == 1, "FR5.3: Sat 0 awarded 1 task");
        check(out_priority.awarded_tasks[1].size() == 1, "FR5.3: Sat 1 awarded 1 task (task 1 only)");

        // Conflict rule: REJECT_ALL (task 0 rejected, neither wins it)
        ConflictOutcome out_reject = resolve_conflicts(inst, profile, ConflictRule::REJECT_ALL);
        check(out_reject.winner_by_task[0] == -1, "FR5.3: Task 0 rejected when both claim under REJECT_ALL");
        check(out_reject.winner_by_task[1] == 1, "FR5.3: Uncontested task 1 still awarded under REJECT_ALL");
    }

    // ------------------------------------------------------------------------
    // FR5.2: Utility Calculation (Marginal Contribution & Payoff)
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 10.0, 10.0, 1));
        inst.satellites.push_back(make_sat(1, 10.0, 10.0, 1));
        inst.tasks.push_back(make_task(0, 40.0, 2.0, 2.0, 1));
        inst.tasks.push_back(make_task(1, 25.0, 2.0, 2.0, 1));

        StrategyProfile disjoint_profile = {{0}, {1}};
        double u0 = compute_utility(inst, 0, disjoint_profile, UtilityModel::MARGINAL_CONTRIBUTION);
        double u1 = compute_utility(inst, 1, disjoint_profile, UtilityModel::MARGINAL_CONTRIBUTION);
        check(std::abs(u0 - 40.0) < EPS, "FR5.2: Sat 0 marginal contribution equals task 0 value");
        check(std::abs(u1 - 25.0) < EPS, "FR5.2: Sat 1 marginal contribution equals task 1 value");

        // When Sat 1 conflicts on task 0 (which Sat 0 already claims and wins):
        StrategyProfile conflict_profile = {{0}, {0}};
        double u1_conflict = compute_utility(inst, 1, conflict_profile, UtilityModel::MARGINAL_CONTRIBUTION);
        check(std::abs(u1_conflict - 0.0) < EPS, "FR5.2: Sat 1 marginal utility is 0 when conflicting with Sat 0");
    }

    // ------------------------------------------------------------------------
    // FR5.4: Best-Response Updates
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 10.0, 10.0, 1));
        inst.satellites.push_back(make_sat(1, 10.0, 10.0, 1));
        inst.tasks.push_back(make_task(0, 50.0, 2.0, 2.0, 1));
        inst.tasks.push_back(make_task(1, 35.0, 2.0, 2.0, 1));

        // Sat 0 claims task 0
        StrategyProfile profile = {{0}, {}};
        // Sat 1 computes best response
        Strategy br1 = best_response(inst, 1, profile, UtilityModel::MARGINAL_CONTRIBUTION);
        check(br1.size() == 1 && br1[0] == 1, "FR5.4: Sat 1 best response selects uncontested task 1 instead of conflicting on task 0");
    }

    // ------------------------------------------------------------------------
    // FR5.5 & FR5.6: Convergence & Equilibrium Verification
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 10.0, 10.0, 1));
        inst.satellites.push_back(make_sat(1, 10.0, 10.0, 1));
        inst.tasks.push_back(make_task(0, 50.0, 2.0, 2.0, 1));
        inst.tasks.push_back(make_task(1, 35.0, 2.0, 2.0, 1));

        // Suboptimal profile: sat 0 plays empty, leaving task 0 unassigned
        StrategyProfile subopt = {{}, {1}};
        auto check_subopt = verify_equilibrium(inst, subopt);
        check(!check_subopt.is_equilibrium, "FR5.6: Suboptimal state is correctly detected as non-equilibrium");
        check(check_subopt.violating_satellite == 0, "FR5.6: Identifies Satellite 0 as having profitable deviation");
        check(check_subopt.max_gain > 40.0, "FR5.6: Profitable deviation gain identified");

        // Optimal/converged profile: sat 0 plays {0}, sat 1 plays {1}
        StrategyProfile eq = {{0}, {1}};
        check(is_nash_equilibrium(inst, eq), "FR5.6: Nash equilibrium verified for disjoint optimal allocation");
    }

    // ------------------------------------------------------------------------
    // End-to-End Game Solver: Hand-made Case
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 5.0, 10.0, 1));
        inst.satellites.push_back(make_sat(1, 5.0, 10.0, 1));
        inst.tasks.push_back(make_task(0, 40.0, 3.0, 1.0, 1));
        inst.tasks.push_back(make_task(1, 30.0, 3.0, 1.0, 1));
        inst.tasks.push_back(make_task(2, 20.0, 3.0, 1.0, 1));

        Result res = solve_game(inst);
        check(validate(inst, res), "End-to-End: Game result passes validator");
        check(res.assignment.size() == 2, "End-to-End: Exactly 2 tasks assigned (budgets 5.0 each)");
        check(std::abs(res.total_value - 70.0) < EPS, "End-to-End: Game selects 2 most valuable tasks (40 + 30)");
        check(res.extra.at("converged") == 1.0, "FR5.5: Algorithm converged");
        check(res.extra.at("equilibrium") == 1.0, "FR5.6: Result is an equilibrium");
        check(res.extra.at("iterations") >= 1.0, "FR5.5: Iterations tracked");
        check(res.runtime_ms >= 0.0, "End-to-End: Runtime recorded");
    }

    // ------------------------------------------------------------------------
    // End-to-End Game Solver: Empty Instance
    // ------------------------------------------------------------------------
    {
        Instance empty;
        Result res = solve_game(empty);
        check(validate(empty, res), "End-to-End: Empty instance handled and passes validator");
        check(res.total_value == 0.0, "End-to-End: Empty instance total value is 0");
    }

    // ------------------------------------------------------------------------
    // End-to-End Game Solver: Incompatible Capabilities
    // ------------------------------------------------------------------------
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 50.0, 50.0, 1));
        inst.tasks.push_back(make_task(0, 100.0, 2.0, 2.0, 5)); // Requires cap 5
        Result res = solve_game(inst);
        check(validate(inst, res), "End-to-End: Incompatible instance passes validator");
        check(res.assignment.empty(), "End-to-End: Incompatible task left unassigned");
    }

    // ------------------------------------------------------------------------
    // Seeded Random Generated Instances across various sizes & tightness
    // ------------------------------------------------------------------------
    {
        const int sizes[] = {5, 12, 25};
        const double tightness[] = {0.5, 1.0, 1.5};
        bool all_valid = true;
        bool all_converged = true;

        for (int n : sizes) {
            for (double tight : tightness) {
                for (unsigned seed = 1; seed <= 3; ++seed) {
                    Instance inst = generate_instance(n, 3, seed, tight);
                    Result res = solve_game(inst);

                    bool v = validate(inst, res);
                    if (!v) {
                        std::cerr << "Validation failed for n=" << n << " tight=" << tight << " seed=" << seed << '\n';
                    }
                    all_valid = all_valid && v;
                    all_converged = all_converged && (res.extra.at("converged") == 1.0);
                }
            }
        }

        check(all_valid, "End-to-End: All generated instances pass validate()");
        check(all_converged, "FR5.5: All generated instances converge to equilibrium");
    }

    std::cout << "\nAll Game-Theoretic tests passed successfully!\n";
    return 0;
}
