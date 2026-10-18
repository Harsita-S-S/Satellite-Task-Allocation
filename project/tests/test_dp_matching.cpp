#include "solvers/dp.hpp"
#include "solvers/matching.hpp"
#include "solvers/exact.hpp"
#include "feasibility.hpp"
#include "generator.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "[FAIL] " << name << '\n';
        std::exit(1);
    }
    std::cout << "[PASS] " << name << '\n';
}

Satellite sat(int id, double energy, double storage, int cap, double end = 100.0) {
    Satellite s;
    s.id = id;
    s.energy_budget = energy;
    s.storage_cap = storage;
    s.capabilities.insert(cap);
    s.windows.push_back({0.0, end});
    return s;
}

Task task(int id, double value, double energy, double storage, int cap = 1,
          double duration = 2.0, double deadline = 100.0) {
    return Task{id, value, deadline, duration, energy, storage, cap};
}
}

int main() {
    {
        Instance inst;
        inst.satellites.push_back(sat(0, 5.0, 20.0, 1));
        inst.tasks = {task(0, 10.0, 4.0, 1.0), task(1, 8.0, 2.0, 1.0),
                      task(2, 7.0, 3.0, 1.0)};
        Result r = solve_dp(inst, 0.1);
        check(validate(inst, r), "DP result passes validator");
        check(r.assignment.size() == 2, "DP respects energy budget");
        check(std::abs(r.total_value - 15.0) < EPS, "DP selects best energy-feasible pair");
    }
    {
        Instance inst;
        inst.satellites.push_back(sat(0, 10.0, 10.0, 1));
        inst.satellites.push_back(sat(1, 10.0, 10.0, 2));
        inst.tasks = {task(0, 10.0, 1.0, 1.0, 1), task(1, 20.0, 1.0, 1.0, 2)};
        Result r = solve_matching(inst);
        check(validate(inst, r), "matching result passes validator");
        check(r.assignment.size() == 2, "matching assigns compatible tasks");
        check(std::abs(r.total_value - 30.0) < EPS, "matching maximizes this one-to-one case");
    }
    {
        Instance inst;
        inst.satellites.push_back(sat(0, 5.0, 5.0, 1));
        inst.tasks = {task(0, 10.0, 4.0, 1.0), task(1, 8.0, 2.0, 1.0),
                      task(2, 7.0, 3.0, 1.0)};
        Result r = solve_exact(inst);
        check(validate(inst, r), "exact result passes validator");
        check(std::abs(r.total_value - 15.0) < EPS, "exact solver finds known optimum");
    }
    {
        Instance empty;
        check(validate(empty, solve_dp(empty)), "DP handles empty instance");
        check(validate(empty, solve_matching(empty)), "matching handles empty instance");
        check(validate(empty, solve_exact(empty)), "exact handles empty instance");
    }
    {
        bool all_valid = true;
        for (unsigned seed = 1; seed <= 5; ++seed) {
            Instance generated = generate_instance(12, 3, seed, 1.0);
            all_valid = all_valid && validate(generated, solve_dp(generated));
            all_valid = all_valid && validate(generated, solve_matching(generated));
            all_valid = all_valid && validate(generated, solve_exact(generated));
        }
        check(all_valid, "all three solvers return valid results on seeded small instances");
    }
    {
        Instance inst;
        bool threw = false;
        try { (void)solve_dp(inst, 0.0); }
        catch (const std::invalid_argument&) { threw = true; }
        check(threw, "DP rejects invalid energy resolution");
    }
    std::cout << "All DP/matching/exact tests passed.\n";
    return 0;
}
