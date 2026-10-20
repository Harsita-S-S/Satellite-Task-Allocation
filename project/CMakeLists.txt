cmake_minimum_required(VERSION 3.15)
project(SatelliteTaskAllocation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(satellite_core
    src/generator.cpp
    src/feasibility.cpp
    src/solvers/greedy.cpp
    src/solvers/dp.cpp
    src/solvers/matching.cpp
    src/solvers/exact.cpp
    src/solvers/game.cpp
)
target_include_directories(satellite_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(satellite_core PRIVATE -Wall -Wextra)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_generator tests/test_generator.cpp)
    target_link_libraries(test_generator PRIVATE satellite_core)
    add_test(NAME generator COMMAND test_generator)

    add_executable(test_feasibility tests/test_feasibility.cpp)
    target_link_libraries(test_feasibility PRIVATE satellite_core)
    add_test(NAME feasibility COMMAND test_feasibility)

    add_executable(test_greedy tests/test_greedy.cpp)
    target_link_libraries(test_greedy PRIVATE satellite_core)
    add_test(NAME greedy COMMAND test_greedy)

    add_executable(test_dp_matching tests/test_dp_matching.cpp)
    target_link_libraries(test_dp_matching PRIVATE satellite_core)
    add_test(NAME dp_matching_exact COMMAND test_dp_matching)

    add_executable(test_game tests/test_game.cpp)
    target_link_libraries(test_game PRIVATE satellite_core)
    add_test(NAME game COMMAND test_game)
endif()
