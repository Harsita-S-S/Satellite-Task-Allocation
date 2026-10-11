
#ifndef FEASIBILITY_HPP
#define FEASIBILITY_HPP

#include "models.hpp"
#include <vector>

// Checks capability and individual energy/storage requirements.
bool can_perform(const Satellite& satellite, const Task& task);

// Checks capability, combined resource budgets, and whether all tasks
// can be scheduled using the earliest-deadline-first policy.
bool can_add(
    const Satellite& satellite,
    const std::vector<Task>& assigned,
    const Task& task
);

// Validates the exact assignments and start times in a solver result.
// Checks IDs, capabilities, resources, windows, deadlines, overlap,
// reported resource usage (if provided), and total value.
bool validate(const Instance& instance, const Result& result);

#endif