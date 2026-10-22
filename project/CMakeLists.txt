cmake_minimum_required(VERSION 3.15)
project(SatelliteTaskAllocation LANGUAGES CXX)

# --------------------------------------------------
# C++ Configuration
# --------------------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --------------------------------------------------
# Core Library: Phases 1–5
# --------------------------------------------------

add_library(satellite_core
    src/generator.cpp
    src/feasibility.cpp
    src/solvers/greedy.cpp
    src/solvers/dp.cpp
    src/solvers/matching.cpp
    src/solvers/exact.cpp
    src/solvers/game.cpp
)

target_include_directories(satellite_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(satellite_core
    PRIVATE -Wall -Wextra
)

# --------------------------------------------------
# Phase 6: Experimental Benchmarking
# --------------------------------------------------

add_executable(run_all
    experiments/run_all.cpp
)

target_link_libraries(run_all
    PRIVATE satellite_core
)

# --------------------------------------------------
# Testing: Phases 1–5
# --------------------------------------------------

include(CTest)

if(BUILD_TESTING)

    # Phase 1: Generator
    add_executable(test_generator
        tests/test_generator.cpp
    )

    target_link_libraries(test_generator
        PRIVATE satellite_core
    )

    add_test(
        NAME generator
        COMMAND test_generator
    )

    # Phase 2: Feasibility
    add_executable(test_feasibility
        tests/test_feasibility.cpp
    )

    target_link_libraries(test_feasibility
        PRIVATE satellite_core
    )

    add_test(
        NAME feasibility
        COMMAND test_feasibility
    )

    # Phase 3: Greedy Algorithm
    add_executable(test_greedy
        tests/test_greedy.cpp
    )

    target_link_libraries(test_greedy
        PRIVATE satellite_core
    )

    add_test(
        NAME greedy
        COMMAND test_greedy
    )

    # Phase 4: DP, Matching and Exact Solvers
    add_executable(test_dp_matching
        tests/test_dp_matching.cpp
    )

    target_link_libraries(test_dp_matching
        PRIVATE satellite_core
    )

    add_test(
        NAME dp_matching_exact
        COMMAND test_dp_matching
    )

    # Phase 5: Game-Theoretic Algorithm
    add_executable(test_game
        tests/test_game.cpp
    )

    target_link_libraries(test_game
        PRIVATE satellite_core
    )

    add_test(
        NAME game
        COMMAND test_game
    )

endif()