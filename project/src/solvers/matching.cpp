#include "solvers/matching.hpp"
#include "feasibility.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <vector>

namespace {

bool earliest_start(const Satellite& sat, const Task& task, double& start) {
    for (const auto& window : sat.windows) {
        const double candidate = std::max(0.0, window.first);
        if (candidate + task.duration <= window.second + EPS &&
            candidate + task.duration <= task.deadline + EPS) {
            start = candidate;
            return true;
        }
    }
    return false;
}

// Rectangular Hungarian algorithm for minimum cost, rows <= columns.
std::vector<int> hungarian(const std::vector<std::vector<double>>& cost) {
    const int n = static_cast<int>(cost.size());
    if (n == 0) return {};
    const int m = static_cast<int>(cost[0].size());
    std::vector<double> u(n + 1), v(m + 1);
    std::vector<int> p(m + 1), way(m + 1);
    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        std::vector<double> minv(m + 1, std::numeric_limits<double>::infinity());
        std::vector<char> used(m + 1, false);
        do {
            used[j0] = true;
            const int i0 = p[j0];
            double delta = std::numeric_limits<double>::infinity();
            int j1 = 0;
            for (int j = 1; j <= m; ++j) if (!used[j]) {
                const double cur = cost[i0 - 1][j - 1] - u[i0] - v[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            for (int j = 0; j <= m; ++j) {
                if (used[j]) { u[p[j]] += delta; v[j] -= delta; }
                else minv[j] -= delta;
            }
            j0 = j1;
        } while (p[j0] != 0);
        do {
            const int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }
    std::vector<int> assignment(n, -1);
    for (int j = 1; j <= m; ++j)
        if (p[j] != 0) assignment[p[j] - 1] = j - 1;
    return assignment;
}

} // namespace

Result solve_matching(const Instance& instance) {
    const auto begin = std::chrono::steady_clock::now();
    Result result;
    const std::size_t n_tasks = instance.tasks.size();
    const std::size_t n_sats = instance.satellites.size();
    if (n_tasks == 0 || n_sats == 0) {
        result.energy_used.assign(n_sats, 0.0);
        result.storage_used.assign(n_sats, 0.0);
        result.runtime_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - begin).count();
        return result;
    }

    // One column per satellite plus one dummy (unassigned) column per task.
    const std::size_t columns = n_sats + n_tasks;
    const double forbidden = 1e12;
    std::vector<std::vector<double>> cost(n_tasks, std::vector<double>(columns, 0.0));
    std::vector<std::vector<bool>> eligible(n_tasks, std::vector<bool>(n_sats, false));
    for (std::size_t i = 0; i < n_tasks; ++i) {
        for (std::size_t s = 0; s < n_sats; ++s) {
            double start = 0.0;
            const Satellite& sat = instance.satellites[s];
            if (can_add(sat, {}, instance.tasks[i]) && earliest_start(sat, instance.tasks[i], start)) {
                eligible[i][s] = true;
                cost[i][s] = -instance.tasks[i].value;
            } else {
                cost[i][s] = forbidden;
            }
        }
        // Dummy columns have zero cost, so tasks may remain unassigned.
        for (std::size_t d = n_sats; d < columns; ++d) cost[i][d] = 0.0;
    }

    const std::vector<int> chosen = hungarian(cost);
    result.energy_used.assign(n_sats, 0.0);
    result.storage_used.assign(n_sats, 0.0);
    for (std::size_t i = 0; i < n_tasks; ++i) {
        const int col = chosen[i];
        if (col < 0 || static_cast<std::size_t>(col) >= n_sats || !eligible[i][col]) continue;
        const Task& task = instance.tasks[i];
        const Satellite& sat = instance.satellites[static_cast<std::size_t>(col)];
        double start = 0.0;
        if (!earliest_start(sat, task, start)) continue;
        result.assignment[task.id] = sat.id;
        result.start_time[task.id] = start;
        result.total_value += task.value;
        result.energy_used[static_cast<std::size_t>(col)] += task.energy_cost;
        result.storage_used[static_cast<std::size_t>(col)] += task.storage_cost;
        result.value_history.push_back(result.total_value);
    }
    const auto end = std::chrono::steady_clock::now();
    result.runtime_ms = std::chrono::duration<double, std::milli>(end - begin).count();
    return result;
}
