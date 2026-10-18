#include "solvers/exact.hpp"
#include "feasibility.hpp"

#include <algorithm>
#include <chrono>
#include <map>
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

Result solve_exact(const Instance& instance) {
    if (instance.tasks.size() > 18)
        throw std::invalid_argument("solve_exact supports at most 18 tasks; use solve_dp for larger instances");

    const auto begin = std::chrono::steady_clock::now();
    std::vector<Task> tasks = instance.tasks;
    std::stable_sort(tasks.begin(), tasks.end(), [](const Task& a, const Task& b) {
        if (a.value != b.value) return a.value > b.value;
        return a.id < b.id;
    });

    std::vector<std::vector<Task>> current(instance.satellites.size());
    std::vector<std::vector<Task>> best(instance.satellites.size());
    double best_value = 0.0;
    std::vector<double> suffix(tasks.size() + 1, 0.0);
    for (std::size_t i = tasks.size(); i > 0; --i)
        suffix[i - 1] = suffix[i] + tasks[i - 1].value;

    // Branch-and-bound: each task is either skipped or assigned to one
    // satellite. can_add prunes branches that violate the shared feasibility
    // policy (including its deterministic EDF scheduling convention).
    const auto search = [&](const auto& self, std::size_t index, double value) -> void {
        if (value + suffix[index] <= best_value + EPS) return;
        if (index == tasks.size()) {
            if (value > best_value + EPS) {
                best_value = value;
                best = current;
            }
            return;
        }

        const Task& task = tasks[index];
        for (std::size_t s = 0; s < instance.satellites.size(); ++s) {
            if (!can_add(instance.satellites[s], current[s], task)) continue;
            current[s].push_back(task);
            self(self, index + 1, value + task.value);
            current[s].pop_back();
        }
        self(self, index + 1, value);
    };
    search(search, 0, 0.0);

    Result result;
    result.energy_used.assign(instance.satellites.size(), 0.0);
    result.storage_used.assign(instance.satellites.size(), 0.0);
    for (std::size_t s = 0; s < best.size(); ++s) {
        std::map<int, double> starts;
        if (!make_schedule(instance.satellites[s], best[s], starts))
            throw std::logic_error("internal error: best assignment could not be scheduled");
        for (const Task& task : best[s]) {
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
