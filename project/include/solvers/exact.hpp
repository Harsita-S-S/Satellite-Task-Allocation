#ifndef EXACT_HPP
#define EXACT_HPP

#include "models.hpp"

// Exhaustive branch-and-bound optimizer for small instances. Throws
// std::invalid_argument when there are more than 18 tasks.
Result solve_exact(const Instance& instance);

#endif
