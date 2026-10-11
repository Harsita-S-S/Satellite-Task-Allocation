
#include "feasibility.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace {

bool close_enough(double a, double b) {
    return std::abs(a - b) <= EPS;
}

bool has_valid_windows(const Satellite& satellite) {
    double previous_end = 0.0;
    bool first = true;

    for (const auto& window : satellite.windows) {
        const double start = window.first;
        const double end = window.second;

        if (!std::isfinite(start) || !std::isfinite(end) ||
            start >= end) {
            return false;
        }

        if (!first && start < previous_end - EPS) {
            return false;
        }

        previous_end = end;
        first = false;
    }

    return true;
}

bool task_fits_window(
    const Task& task,
    double earliest_start,
    const Satellite& satellite,
    double& chosen_start
) {
    for (const auto& window : satellite.windows) {
        const double start = std::max(earliest_start, window.first);
        const double finish = start + task.duration;

        if (start <= window.second + EPS &&
            finish <= window.second + EPS &&
            finish <= task.deadline + EPS) {
            chosen_start = start;
            return true;
        }
    }

    return false;
}

// Schedules tasks in earliest-deadline-first order.
// This is a deterministic scheduling policy, not a proof that every
// theoretically feasible ordering will be discovered.
bool schedule_earliest_deadline_first(
    const Satellite& satellite,
    const std::vector<Task>& tasks
) {
    if (!has_valid_windows(satellite)) {
        return false;
    }

    std::vector<Task> ordered = tasks;

    std::stable_sort(
        ordered.begin(),
        ordered.end(),
        [](const Task& a, const Task& b) {
            if (a.deadline != b.deadline) {
                return a.deadline < b.deadline;
            }
            return a.duration < b.duration;
        }
    );

    double current_time = 0.0;

    for (const Task& task : ordered) {
        double start = 0.0;

        if (!task_fits_window(task, current_time, satellite, start)) {
            return false;
        }

        current_time = start + task.duration;
    }

    return true;
}

bool valid_task_fields(const Task& task) {
    return std::isfinite(task.value) &&
           std::isfinite(task.deadline) &&
           std::isfinite(task.duration) &&
           std::isfinite(task.energy_cost) &&
           std::isfinite(task.storage_cost) &&
           task.value >= 0.0 &&
           task.deadline >= 0.0 &&
           task.duration > 0.0 &&
           task.energy_cost >= 0.0 &&
           task.storage_cost >= 0.0;
}

bool valid_satellite_fields(const Satellite& satellite) {
    return std::isfinite(satellite.energy_budget) &&
           std::isfinite(satellite.storage_cap) &&
           satellite.energy_budget >= 0.0 &&
           satellite.storage_cap >= 0.0;
}

} // namespace

bool can_perform(const Satellite& satellite, const Task& task) {
    if (!valid_task_fields(task) ||
        !valid_satellite_fields(satellite)) {
        return false;
    }

    if (satellite.capabilities.count(task.required_cap) == 0) {
        return false;
    }

    if (task.energy_cost > satellite.energy_budget + EPS) {
        return false;
    }

    if (task.storage_cost > satellite.storage_cap + EPS) {
        return false;
    }

    return true;
}

bool can_add(
    const Satellite& satellite,
    const std::vector<Task>& assigned,
    const Task& task
) {
    if (!can_perform(satellite, task)) {
        return false;
    }

    std::vector<Task> combined = assigned;
    std::set<int> task_ids;

    double energy_needed = 0.0;
    double storage_needed = 0.0;

    for (const Task& existing : assigned) {
        if (!valid_task_fields(existing) ||
            satellite.capabilities.count(existing.required_cap) == 0) {
            return false;
        }

        if (!task_ids.insert(existing.id).second) {
            return false;
        }

        energy_needed += existing.energy_cost;
        storage_needed += existing.storage_cost;

        if (!std::isfinite(energy_needed) ||
            !std::isfinite(storage_needed)) {
            return false;
        }
    }

    if (!task_ids.insert(task.id).second) {
        return false;
    }

    energy_needed += task.energy_cost;
    storage_needed += task.storage_cost;

    if (energy_needed > satellite.energy_budget + EPS ||
        storage_needed > satellite.storage_cap + EPS) {
        return false;
    }

    combined.push_back(task);

    return schedule_earliest_deadline_first(satellite, combined);
}

bool validate(const Instance& instance, const Result& result) {
    std::map<int, const Task*> tasks_by_id;
    std::map<int, const Satellite*> satellites_by_id;

    // Reject invalid fields and duplicate IDs in the instance itself.
    for (const Task& task : instance.tasks) {
        if (!valid_task_fields(task)) {
            return false;
        }

        if (!tasks_by_id.emplace(task.id, &task).second) {
            return false;
        }
    }

    for (const Satellite& satellite : instance.satellites) {
        if (!valid_satellite_fields(satellite) ||
            !has_valid_windows(satellite)) {
            return false;
        }

        if (!satellites_by_id.emplace(satellite.id, &satellite).second) {
            return false;
        }
    }

    // A start time must exist for every assigned task.
    // Unassigned tasks must not have a start time in the result.
    for (const auto& entry : result.start_time) {
        if (result.assignment.count(entry.first) == 0 ||
            !std::isfinite(entry.second)) {
            return false;
        }
    }

    for (const auto& entry : result.assignment) {
        const int task_id = entry.first;
        const int satellite_id = entry.second;

        if (tasks_by_id.count(task_id) == 0 ||
            satellites_by_id.count(satellite_id) == 0 ||
            result.start_time.count(task_id) == 0) {
            return false;
        }
    }

    std::map<int, std::vector<std::pair<double, double>>> schedules;
    std::map<int, double> energy_used_by_id;
    std::map<int, double> storage_used_by_id;

    double calculated_value = 0.0;

    for (const auto& entry : result.assignment) {
        const int task_id = entry.first;
        const int satellite_id = entry.second;

        const Task& task = *tasks_by_id.at(task_id);
        const Satellite& satellite = *satellites_by_id.at(satellite_id);
        const double start = result.start_time.at(task_id);
        const double finish = start + task.duration;

        if (!can_perform(satellite, task)) {
            return false;
        }

        if (!std::isfinite(finish) || start < -EPS) {
            return false;
        }

        // The task must fit entirely inside one observation window.
        bool inside_window = false;

        for (const auto& window : satellite.windows) {
            if (start >= window.first - EPS &&
                finish <= window.second + EPS) {
                inside_window = true;
                break;
            }
        }

        if (!inside_window || finish > task.deadline + EPS) {
            return false;
        }

        schedules[satellite_id].push_back({start, finish});
        energy_used_by_id[satellite_id] += task.energy_cost;
        storage_used_by_id[satellite_id] += task.storage_cost;
        calculated_value += task.value;
    }

    // Check combined resource budgets.
    for (const auto& entry : satellites_by_id) {
        const int satellite_id = entry.first;
        const Satellite& satellite = *entry.second;

        if (energy_used_by_id[satellite_id] >
                satellite.energy_budget + EPS ||
            storage_used_by_id[satellite_id] >
                satellite.storage_cap + EPS) {
            return false;
        }
    }

    // Tasks assigned to the same satellite must not overlap.
    for (auto& entry : schedules) {
        auto& schedule = entry.second;

        std::sort(
            schedule.begin(),
            schedule.end(),
            [](const auto& a, const auto& b) {
                return a.first < b.first;
            }
        );

        for (std::size_t i = 1; i < schedule.size(); ++i) {
            if (schedule[i].first < schedule[i - 1].second - EPS) {
                return false;
            }
        }
    }

    // The reported objective value must match the assignments.
    if (!std::isfinite(result.total_value) ||
        !close_enough(result.total_value, calculated_value)) {
        return false;
    }

    // If resource-usage vectors are supplied, verify them.
    // Their positions correspond to the order of instance.satellites.
    if (!result.energy_used.empty()) {
        if (result.energy_used.size() != instance.satellites.size()) {
            return false;
        }

        for (std::size_t i = 0; i < instance.satellites.size(); ++i) {
            const int id = instance.satellites[i].id;
            const double reported = result.energy_used[i];

            if (!std::isfinite(reported) || reported < -EPS ||
                !close_enough(reported, energy_used_by_id[id])) {
                return false;
            }
        }
    }

    if (!result.storage_used.empty()) {
        if (result.storage_used.size() != instance.satellites.size()) {
            return false;
        }

        for (std::size_t i = 0; i < instance.satellites.size(); ++i) {
            const int id = instance.satellites[i].id;
            const double reported = result.storage_used[i];

            if (!std::isfinite(reported) || reported < -EPS ||
                !close_enough(reported, storage_used_by_id[id])) {
                return false;
            }
        }
    }

    return true;
}