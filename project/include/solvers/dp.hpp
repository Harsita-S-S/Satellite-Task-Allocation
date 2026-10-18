#ifndef DP_HPP
#define DP_HPP

#include "models.hpp"

// Multi-satellite knapsack heuristic using energy discretization. A smaller
// energy_unit improves resolution but increases memory/time requirements.
// Every selected task is checked against storage, capability, and scheduling.
Result solve_dp(const Instance& instance, double energy_unit = 0.1);

#endif
