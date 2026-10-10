#ifndef MODELS_HPP
#define MODELS_HPP

#include <vector>
#include <set>
#include <map>
#include <string>
#include <utility>

const double EPS = 1e-9;

// Assumptions:
// - id == index for satellites
// - windows are sorted and non-overlapping with start < end
// - energy and storage have no recharge or downlink

struct Task {
    int id;
    double value;
    double deadline;
    double duration;
    double energy_cost;
    double storage_cost;
    int required_cap;
};

struct Satellite {
    int id;
    double energy_budget;
    double storage_cap;
    std::set<int> capabilities;
    std::vector<std::pair<double, double> > windows;
};

struct Instance {
    std::vector<Task> tasks;
    std::vector<Satellite> satellites;
    unsigned seed = 0;
};

struct Result {
    std::map<int, int> assignment;
    std::map<int, double> start_time;
    double total_value = 0.0;
    double runtime_ms = 0.0;
    std::vector<double> energy_used;
    std::vector<double> storage_used;
    std::map<std::string, double> extra;
    std::vector<double> value_history;
};

#endif
