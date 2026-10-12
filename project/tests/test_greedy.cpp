#include "solvers/greedy.hpp"
#include "feasibility.hpp"
#include "generator.hpp"

#include <cassert>
#include <iostream>
#include <string>

using namespace std;

static void check(bool condition, const string& name) {
    if (condition) {
        cout << "[PASS] " << name << '\n';
    } else {
        cout << "[FAIL] " << name << '\n';
        assert(condition);
    }
}

static Satellite make_sat(int id, double energy, double storage,
                          int cap, double w_end) {
    Satellite s;
    s.id = id;
    s.energy_budget = energy;
    s.storage_cap = storage;
    s.capabilities.insert(cap);
    s.windows.push_back({0.0, w_end});
    return s;
}

int main() {
    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 5.0, 100.0, 1, 100.0));
        inst.tasks.push_back(Task{0, 10.0, 100.0, 2.0, 4.0, 1.0, 1});
        inst.tasks.push_back(Task{1, 9.0, 100.0, 2.0, 2.0, 1.0, 1});
        inst.tasks.push_back(Task{2, 6.0, 100.0, 2.0, 3.0, 1.0, 1});

        Result r = solve_greedy(inst);
        check(r.assignment.count(1) == 1, "highest ratio task assigned");
        check(r.assignment.count(2) == 1, "second fitting task assigned");
        check(r.assignment.count(0) == 0, "task exceeding energy skipped");
        check(r.total_value == 15.0, "total value correct");
        check(r.value_history.size() == 2, "value history per assignment");
        check(r.runtime_ms >= 0.0, "runtime recorded");
        check(validate(inst, r), "hand-made result passes validate");
    }

    {
        Instance inst;
        inst.satellites.push_back(make_sat(0, 50.0, 50.0, 1, 100.0));
        inst.tasks.push_back(Task{0, 10.0, 100.0, 2.0, 1.0, 1.0, 3});
        Result r = solve_greedy(inst);
        check(r.assignment.empty(), "no eligible satellite -> unassigned");
        check(validate(inst, r), "empty result passes validate");
    }

    {
        Instance inst;
        Result r = solve_greedy(inst);
        check(r.total_value == 0.0 && validate(inst, r),
              "empty instance handled");
    }

    const int sizes[] = {5, 20, 50, 200};
    const double tightness[] = {0.3, 1.0, 2.0};
    for (int n : sizes) {
        for (double tight : tightness) {
            for (unsigned seed = 1; seed <= 5; ++seed) {
                Instance inst = generate_instance(n, 3, seed, tight);
                Result r = solve_greedy(inst);
                check(validate(inst, r),
                      "validate n=" + to_string(n) +
                      " tight=" + to_string(tight) +
                      " seed=" + to_string(seed));
            }
        }
    }

    cout << "All greedy tests passed.\n";
    return 0;
}