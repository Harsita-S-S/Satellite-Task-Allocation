#include "solvers/greedy.hpp"
#include "feasibility.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <vector>

namespace {

double priority_score(const Task& task) {
    if (task.energy_cost <= EPS) {
        return 1e18 + task.value;
    }

    return task.value / task.energy_cost;
}

bool build_schedule(const Satellite& sat,
                    const std::vector<Task>& tasks,
                    std::vector<std::pair<int, double> >& starts) {
    std::vector<Task> ordered = tasks;

    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const Task& a, const Task& b) {
                         if (a.deadline != b.deadline) {
                             return a.deadline < b.deadline;
                         }
                         return a.duration < b.duration;
                     });

    double current = 0.0;

    for (const Task& task : ordered) {
        bool placed = false;

        for (const auto& window : sat.windows) {
            double start = std::max(current, window.first);
            double finish = start + task.duration;

            if (start <= window.second + EPS &&
                finish <= window.second + EPS &&
                finish <= task.deadline + EPS) {

                starts.push_back({task.id, start});
                current = finish;
                placed = true;
                break;
            }
        }

        if (!placed) {
            return false;
        }
    }

    return true;
}

} // namespace

Result solve_greedy(const Instance& instance) {
    auto begin = std::chrono::steady_clock::now();

    Result result;
    std::size_t n = instance.satellites.size();

    std::vector<Task> tasks = instance.tasks;

    std::stable_sort(tasks.begin(), tasks.end(),
                     [](const Task& a, const Task& b) {
                         double pa = priority_score(a);
                         double pb = priority_score(b);

                         if (pa != pb) return pa > pb;
                         if (a.value != b.value) {
                             return a.value > b.value;
                         }

                         return a.id < b.id;
                     });

    std::vector<std::vector<Task> > assigned(n);

    result.energy_used.assign(n, 0.0);
    result.storage_used.assign(n, 0.0);

    for (const Task& task : tasks) {
        for (std::size_t s = 0; s < n; s++) {
            if (!can_add(instance.satellites[s],
                         assigned[s], task)) {
                continue;
            }

            assigned[s].push_back(task);

            result.assignment[task.id] =
                instance.satellites[s].id;

            result.energy_used[s] += task.energy_cost;
            result.storage_used[s] += task.storage_cost;
            result.total_value += task.value;

            result.value_history.push_back(result.total_value);
            break;
        }
    }

    for (std::size_t s = 0; s < n; s++) {
        if (assigned[s].empty()) {
            continue;
        }

        std::vector<std::pair<int, double> > starts;

        build_schedule(instance.satellites[s], assigned[s], starts);

        for (const auto& item : starts) {
            result.start_time[item.first] = item.second;
        }
    }

    auto end = std::chrono::steady_clock::now();

    result.runtime_ms =
        std::chrono::duration<double, std::milli>(end - begin).count();

    return result;
}