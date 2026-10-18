#ifndef MATCHING_HPP
#define MATCHING_HPP

#include "models.hpp"

// Hungarian maximum-weight bipartite matching relaxation. Each task and each
// satellite can appear in at most one match; this deliberately relaxes the
// real problem's ability to assign multiple tasks to one satellite.
Result solve_matching(const Instance& instance);

#endif
