#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "generator.hpp"
#include "feasibility.hpp"

#include "solvers/greedy.hpp"
#include "solvers/dp.hpp"
#include "solvers/matching.hpp"
#include "solvers/exact.hpp"
#include "solvers/game.hpp"

using namespace std;

// ------------------------------------------------------------
// Experiment configuration
// ------------------------------------------------------------

struct ExperimentConfig {
    int num_tasks = 10;
    int num_sats = 4;
    int runs = 5;
    unsigned base_seed = 1000;
    double tightness = 1.0;
    string output_file = "results/benchmark_results.csv";
};

// ------------------------------------------------------------
// CSV helper
// ------------------------------------------------------------

string csv_escape(const string& text) {
    string escaped = "\"";

    for (char ch : text) {
        if (ch == '"') {
            escaped += "\"\"";
        } else {
            escaped += ch;
        }
    }

    escaped += "\"";
    return escaped;
}

// ------------------------------------------------------------
// Resource utilization
// ------------------------------------------------------------

double calculate_energy_utilization(
    const Instance& instance,
    const Result& result
) {
    vector<double> used(instance.satellites.size(), 0.0);

    map<int, const Task*> tasks_by_id;

    for (const auto& task : instance.tasks) {
        tasks_by_id[task.id] = &task;
    }

    for (const auto& entry : result.assignment) {
        int task_id = entry.first;
        int sat_id = entry.second;

        auto task_it = tasks_by_id.find(task_id);

        if (task_it == tasks_by_id.end()) {
            continue;
        }

        if (sat_id < 0 ||
            static_cast<size_t>(sat_id) >= used.size()) {
            continue;
        }

        used[sat_id] += task_it->second->energy_cost;
    }

    double total_used = 0.0;
    double total_budget = 0.0;

    for (size_t i = 0; i < instance.satellites.size(); ++i) {
        total_used += used[i];
        total_budget += instance.satellites[i].energy_budget;
    }

    if (total_budget <= 0.0) {
        return 0.0;
    }

    return 100.0 * total_used / total_budget;
}

double calculate_storage_utilization(
    const Instance& instance,
    const Result& result
) {
    vector<double> used(instance.satellites.size(), 0.0);

    map<int, const Task*> tasks_by_id;

    for (const auto& task : instance.tasks) {
        tasks_by_id[task.id] = &task;
    }

    for (const auto& entry : result.assignment) {
        int task_id = entry.first;
        int sat_id = entry.second;

        auto task_it = tasks_by_id.find(task_id);

        if (task_it == tasks_by_id.end()) {
            continue;
        }

        if (sat_id < 0 ||
            static_cast<size_t>(sat_id) >= used.size()) {
            continue;
        }

        used[sat_id] += task_it->second->storage_cost;
    }

    double total_used = 0.0;
    double total_capacity = 0.0;

    for (size_t i = 0; i < instance.satellites.size(); ++i) {
        total_used += used[i];
        total_capacity += instance.satellites[i].storage_cap;
    }

    if (total_capacity <= 0.0) {
        return 0.0;
    }

    return 100.0 * total_used / total_capacity;
}

// ------------------------------------------------------------
// Run one algorithm and write its result
// ------------------------------------------------------------

void record_result(
    ofstream& csv,
    const Instance& instance,
    const ExperimentConfig& config,
    const string& algorithm,
    unsigned seed,
    const function<Result(const Instance&)>& solver
) {
    try {
        Result result = solver(instance);

        bool feasible = validate(instance, result);

        double iterations = -1.0;
        double converged = -1.0;
        double equilibrium = -1.0;

        auto it = result.extra.find("iterations");

        if (it != result.extra.end()) {
            iterations = it->second;
        }

        it = result.extra.find("converged");

        if (it != result.extra.end()) {
            converged = it->second;
        }

        it = result.extra.find("equilibrium");

        if (it != result.extra.end()) {
            equilibrium = it->second;
        }

        csv
            << seed << ","
            << config.num_tasks << ","
            << config.num_sats << ","
            << config.tightness << ","
            << csv_escape(algorithm) << ","
            << result.total_value << ","
            << result.runtime_ms << ","
            << (feasible ? 1 : 0) << ","
            << calculate_energy_utilization(instance, result) << ","
            << calculate_storage_utilization(instance, result) << ","
            << iterations << ","
            << converged << ","
            << equilibrium << ","
            << csv_escape(feasible ? "" : "Validation failed")
            << "\n";

        cout
            << "Seed " << seed
            << " | " << algorithm
            << " | Value: " << result.total_value
            << " | Runtime: " << result.runtime_ms << " ms"
            << " | Feasible: " << (feasible ? "YES" : "NO")
            << "\n";
    }
    catch (const exception& error) {
        csv
            << seed << ","
            << config.num_tasks << ","
            << config.num_sats << ","
            << config.tightness << ","
            << csv_escape(algorithm) << ","
            << ","
            << ","
            << 0 << ","
            << ","
            << ","
            << ","
            << ","
            << ","
            << csv_escape(error.what())
            << "\n";

        cerr
            << "ERROR: " << algorithm
            << " failed on seed " << seed
            << ": " << error.what()
            << "\n";
    }
}

// ------------------------------------------------------------
// Experiment runner
// ------------------------------------------------------------

void run_experiments(const ExperimentConfig& config) {
    if (config.num_tasks <= 0 ||
        config.num_sats <= 0 ||
        config.runs <= 0 ||
        !isfinite(config.tightness) ||
        config.tightness <= 0.0) {
        throw invalid_argument(
            "Tasks, satellites and runs must be positive; "
            "tightness must be finite and positive."
        );
    }

    filesystem::path output_path(config.output_file);

    if (!output_path.parent_path().empty()) {
        filesystem::create_directories(
            output_path.parent_path()
        );
    }

    ofstream csv(config.output_file);

    if (!csv.is_open()) {
        throw runtime_error(
            "Could not open output file: " + config.output_file
        );
    }

    csv << fixed << setprecision(6);

    csv
        << "seed,"
        << "num_tasks,"
        << "num_sats,"
        << "tightness,"
        << "algorithm,"
        << "total_value,"
        << "runtime_ms,"
        << "feasible,"
        << "energy_utilization_pct,"
        << "storage_utilization_pct,"
        << "iterations,"
        << "converged,"
        << "equilibrium,"
        << "error\n";

    for (int run = 0; run < config.runs; ++run) {
        unsigned seed = config.base_seed
                      + static_cast<unsigned>(run);

        cout << "\n====================================\n";
        cout << "Experiment " << (run + 1)
             << " / " << config.runs << "\n";
        cout << "Seed: " << seed << "\n";
        cout << "====================================\n";

        Instance instance = generate_instance(
            config.num_tasks,
            config.num_sats,
            seed,
            config.tightness
        );

        record_result(
            csv, instance, config, "Greedy", seed,
            solve_greedy
        );

        record_result(
            csv, instance, config, "Dynamic Programming", seed,
            [](const Instance& problem) {
                return solve_dp(problem);
            }
        );

        record_result(
            csv, instance, config, "Hungarian Matching", seed,
            solve_matching
        );

        if (config.num_tasks <= 18) {
            record_result(
                csv, instance, config, "Exact", seed,
                solve_exact
            );
        } else {
            csv
                << seed << ","
                << config.num_tasks << ","
                << config.num_sats << ","
                << config.tightness << ","
                << csv_escape("Exact") << ","
                << ","
                << ","
                << ","
                << ","
                << ","
                << ","
                << ","
                << ","
                << csv_escape(
                    "Skipped: exact solver supports at most 18 tasks"
                )
                << "\n";

            cout
                << "Exact solver skipped: "
                << "more than 18 tasks.\n";
        }

        record_result(
            csv, instance, config, "Game Theory", seed,
            [](const Instance& problem) {
                return solve_game(problem);
            }
        );
    }

    csv.close();

    cout << "\n====================================\n";
    cout << "Experiments completed.\n";
    cout << "Results saved to: " << config.output_file << "\n";
    cout << "====================================\n";
}

// ------------------------------------------------------------
// Main
// ------------------------------------------------------------

int main(int argc, char* argv[]) {
    try {
        ExperimentConfig config;

        if (argc > 1) {
            config.num_tasks = stoi(argv[1]);
        }

        if (argc > 2) {
            config.num_sats = stoi(argv[2]);
        }

        if (argc > 3) {
            config.runs = stoi(argv[3]);
        }

        if (argc > 4) {
            config.tightness = stod(argv[4]);
        }

        if (argc > 5) {
            config.base_seed = stoul(argv[5]);
        }

        if (argc > 6) {
            config.output_file = argv[6];
        }

        cout << fixed << setprecision(3);
        cout << "Satellite Task Allocation Benchmark\n";
        cout << "Tasks: " << config.num_tasks << "\n";
        cout << "Satellites: " << config.num_sats << "\n";
        cout << "Runs: " << config.runs << "\n";
        cout << "Tightness: " << config.tightness << "\n";
        cout << "Base seed: " << config.base_seed << "\n";

        run_experiments(config);

        return 0;
    }
    catch (const exception& error) {
        cerr << "Benchmark error: " << error.what() << "\n";
        return 1;
    }
}