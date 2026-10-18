#include "solvers/dp.hpp"
#include "feasibility.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace {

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
            if (start <= window.second + EPS && finish <= window.second + EPS &&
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

} // namespace

Result solve_dp(const Instance& instance, double energy_unit) {
    if (!std::isfinite(energy_unit) || energy_unit <= 0.0)
        throw std::invalid_argument("energy_unit must be finite and greater than zero");

    const auto begin = std::chrono::steady_clock::now();
    Result result;
    const std::size_t n_sats = instance.satellites.size();
    std::vector<std::vector<Task>> assigned(n_sats);
    std::vector<bool> used(instance.tasks.size(), false);

    // For each satellite, solve a 0/1 knapsack relaxation over energy.
    // Satellite order breaks cross-satellite conflicts deterministically.
    for (std::size_t s = 0; s < n_sats; ++s) {
        const Satellite& sat = instance.satellites[s];
        if (!std::isfinite(sat.energy_budget) || sat.energy_budget < 0.0) continue;
        const double raw_capacity = std::floor((sat.energy_budget + EPS) / energy_unit);
        if (raw_capacity > 2000000.0)
            throw std::invalid_argument("energy_unit is too small for this energy budget");
        const std::size_t capacity = static_cast<std::size_t>(std::max(0.0, raw_capacity));

        std::vector<std::size_t> candidates, weights;
        for (std::size_t i = 0; i < instance.tasks.size(); ++i) {
            if (used[i] || !can_perform(sat, instance.tasks[i])) continue;
            const double w = std::ceil(std::max(0.0, instance.tasks[i].energy_cost - EPS) / energy_unit);
            if (w <= static_cast<double>(capacity)) {
                candidates.push_back(i);
                weights.push_back(static_cast<std::size_t>(w));
            }
        }

        // table[i][c] = best value from the first i candidates and capacity c.
        std::vector<std::vector<double>> table(
            candidates.size() + 1, std::vector<double>(capacity + 1, 0.0));
        for (std::size_t i = 1; i <= candidates.size(); ++i) {
            const Task& task = instance.tasks[candidates[i - 1]];
            const std::size_t weight = weights[i - 1];
            for (std::size_t c = 0; c <= capacity; ++c) {
                table[i][c] = table[i - 1][c];
                if (weight <= c)
                    table[i][c] = std::max(table[i][c], table[i - 1][c - weight] + task.value);
            }
        }
        std::vector<std::size_t> selected;
        std::size_t c = capacity;
        for (std::size_t i = candidates.size(); i > 0; --i) {
            if (table[i][c] > table[i - 1][c] + EPS) {
                selected.push_back(candidates[i - 1]);
                c -= weights[i - 1];
            }
        }
        std::stable_sort(selected.begin(), selected.end(), [&](std::size_t a, std::size_t b) {
            if (instance.tasks[a].value != instance.tasks[b].value)
                return instance.tasks[a].value > instance.tasks[b].value;
            return instance.tasks[a].id < instance.tasks[b].id;
        });
        for (std::size_t index : selected) {
            if (can_add(sat, assigned[s], instance.tasks[index])) {
                assigned[s].push_back(instance.tasks[index]);
                used[index] = true;
            }
        }
    }

    result.energy_used.assign(n_sats, 0.0);
    result.storage_used.assign(n_sats, 0.0);
    for (std::size_t s = 0; s < n_sats; ++s) {
        std::map<int, double> starts;
        if (!make_schedule(instance.satellites[s], assigned[s], starts)) continue;
        for (const Task& task : assigned[s]) {
            result.assignment[task.id] = instance.satellites[s].id;
            result.start_time[task.id] = starts.at(task.id);
            result.total_value += task.value;
            result.energy_used[s] += task.energy_cost;
            result.storage_used[s] += task.storage_cost;
            result.value_history.push_back(result.total_value);
        }
    }
    const auto end = std::chrono::steady_clock::now();
    result.runtime_ms = std::chrono::duration<double, std::milli>(end - begin).count();
    return result;
}
