
#include "feasibility.hpp"

#include <cassert>
#include <iostream>
#include <string>

using namespace std;

void check(bool condition, const string& name) {
    if (condition) {
        cout << "[PASS] " << name << '\n';
    } else {
        cout << "[FAIL] " << name << '\n';
        assert(condition);
    }
}

Task make_task(
    int id,
    double value,
    double deadline,
    double duration,
    double energy,
    double storage,
    int capability
) {
    return Task{
        id, value, deadline, duration, energy, storage, capability
    };
}

Satellite make_satellite() {
    Satellite satellite;
    satellite.id = 0;
    satellite.energy_budget = 10.0;
    satellite.storage_cap = 10.0;
    satellite.capabilities.insert(1);
    satellite.windows.push_back({0.0, 10.0});
    satellite.windows.push_back({20.0, 30.0});
    return satellite;
}

int main() {
    const Task t1 = make_task(1, 10.0, 8.0, 3.0, 2.0, 2.0, 1);
    const Task t2 = make_task(2, 20.0, 10.0, 3.0, 3.0, 3.0, 1);
    const Task wrong_cap = make_task(3, 5.0, 8.0, 2.0, 1.0, 1.0, 4);
    const Task too_expensive =
        make_task(4, 5.0, 8.0, 2.0, 11.0, 1.0, 1);

    const Satellite satellite = make_satellite();

    // 1. Individual task feasibility.
    check(can_perform(satellite, t1),
          "capable satellite can perform task");

    check(!can_perform(satellite, wrong_cap),
          "rejects missing capability");

    check(!can_perform(satellite, too_expensive),
          "rejects task exceeding individual resource budget");

    // 2. Adding tasks to an existing assignment.
    check(can_add(satellite, {t1}, t2),
          "accepts two tasks that fit resources and schedule");

    const Task duplicate_id =
        make_task(1, 5.0, 8.0, 1.0, 1.0, 1.0, 1);

    check(!can_add(satellite, {t1}, duplicate_id),
          "rejects duplicate task ID");

    const Task t3 = make_task(3, 5.0, 4.0, 3.0, 1.0, 1.0, 1);
    const Task t4 = make_task(4, 4.0, 4.0, 3.0, 1.0, 1.0, 1);

    check(!can_add(satellite, {t3}, t4),
          "rejects tasks that cannot fit the available windows");

    const Task too_much_energy =
        make_task(5, 1.0, 9.0, 1.0, 9.0, 1.0, 1);

    check(!can_add(satellite, {t1}, too_much_energy),
          "rejects combined energy-budget violation");

    // 3. Build a valid instance and result.
    Instance instance;
    instance.tasks = {t1, t2};
    instance.satellites = {satellite};
    instance.seed = 42;

    Result result;
    result.assignment[1] = 0;
    result.assignment[2] = 0;
    result.start_time[1] = 0.0;
    result.start_time[2] = 3.0;
    result.total_value = 30.0;
    result.energy_used = {5.0};
    result.storage_used = {5.0};

    check(validate(instance, result),
          "accepts a valid complete result");

    // 4. Reject overlapping tasks.
    Result overlap = result;
    overlap.start_time[2] = 2.0;

    check(!validate(instance, overlap),
          "rejects overlapping tasks");

    // 5. Reject a task that misses its deadline.
    Result late = result;
    late.start_time[2] = 8.0;

    check(!validate(instance, late),
          "rejects a task finishing after its deadline");

    // 6. Reject unknown task and satellite IDs.
    Result bad_task_id = result;
    bad_task_id.assignment[99] = 0;
    bad_task_id.start_time[99] = 0.0;

    check(!validate(instance, bad_task_id),
          "rejects an unknown task ID");

    Result bad_satellite_id = result;
    bad_satellite_id.assignment[1] = 99;

    check(!validate(instance, bad_satellite_id),
          "rejects an unknown satellite ID");

    // 7. Reject incorrect reported total value.
    Result bad_value = result;
    bad_value.total_value = 999.0;

    check(!validate(instance, bad_value),
          "rejects incorrect total value");

    // 8. Reject incorrect reported resource usage.
    Result bad_energy = result;
    bad_energy.energy_used[0] = 1.0;

    check(!validate(instance, bad_energy),
          "rejects incorrect reported energy usage");

    Result bad_storage = result;
    bad_storage.storage_used[0] = 1.0;

    check(!validate(instance, bad_storage),
          "rejects incorrect reported storage usage");

    // 9. Reject missing start times.
    Result missing_start = result;
    missing_start.start_time.erase(2);

    check(!validate(instance, missing_start),
          "rejects an assigned task without a start time");

    cout << "\nAll feasibility tests passed.\n";
    return 0;
}