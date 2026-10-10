#include <iostream>
#include <cassert>
#include "generator.hpp"
using namespace std;

void check(bool ok, string name) {
    if (ok) cout << "[PASS] " << name << endl;
    else    cout << "[FAIL] " << name << endl;
    assert(ok);
}

int main() {
    Instance a = generate_instance(8, 3, 42, 0.6);

    cout << "TASKS" << endl;
    for (int i = 0; i < a.tasks.size(); i++) {
        Task t = a.tasks[i];
        cout << "task " << t.id
             << " value=" << t.value
             << " deadline=" << t.deadline
             << " duration=" << t.duration
             << " energy=" << t.energy_cost
             << " storage=" << t.storage_cost
             << " cap=" << t.required_cap << endl;
    }

    cout << "SATELLITES" << endl;
    for (int i = 0; i < a.satellites.size(); i++) {
        Satellite s = a.satellites[i];
        cout << "sat " << s.id
             << " energy=" << s.energy_budget
             << " storage=" << s.storage_cap << endl;
        cout << "  caps:";
        for (int c = 1; c <= 5; c++)
            if (s.capabilities.count(c) == 1) cout << " " << c;
        cout << endl << "  windows:";
        for (int j = 0; j < s.windows.size(); j++)
            cout << " (" << s.windows[j].first << ", " << s.windows[j].second << ")";
        cout << endl;
    }
    cout << endl;


    check(a.tasks.size() == 8, "8 tasks");
    check(a.satellites.size() == 3, "3 satellites");

    Instance b = generate_instance(8, 3, 42, 0.6);
    bool same = true;
    for (int i = 0; i < a.tasks.size(); i++)
        if (a.tasks[i].value != b.tasks[i].value) same = false;
    check(same, "same seed gives same tasks");

    Instance c = generate_instance(8, 3, 43, 0.6);
    check(a.tasks[0].value != c.tasks[0].value, "different seed gives different tasks");

    bool ok = true;
    for (int i = 0; i < a.tasks.size(); i++) {
        Task t = a.tasks[i];
        if (t.value < 10 || t.value > 100) ok = false;
        if (t.duration < 1 || t.duration > 10) ok = false;
        if (t.deadline < 50 || t.deadline > 200) ok = false;
        if (t.energy_cost < 1 || t.energy_cost > 5) ok = false;
        if (t.storage_cost < 5 || t.storage_cost > 20) ok = false;
        if (t.required_cap < 1 || t.required_cap > 5) ok = false;
    }
    check(ok, "task values are inside ranges");

    ok = true;
    for (int i = 0; i < a.satellites.size(); i++) {
        Satellite s = a.satellites[i];
        if (s.id != i) ok = false;
        for (int j = 0; j < s.windows.size(); j++) {
            if (s.windows[j].first >= s.windows[j].second) ok = false;
            if (j > 0 && s.windows[j].first <= s.windows[j - 1].second) ok = false;
        }
    }
    check(ok, "satellite id == index and windows are clean");

    ok = true;
    for (int cap = 1; cap <= 5; cap++) {
        bool found = false;
        for (int i = 0; i < a.satellites.size(); i++)
            if (a.satellites[i].capabilities.count(cap) == 1) found = true;
        if (!found) ok = false;
    }
    check(ok, "every capability is covered");

    Instance tight = generate_instance(8, 3, 42, 0.3);
    Instance loose = generate_instance(8, 3, 42, 1.0);
    check(tight.satellites[0].energy_budget < loose.satellites[0].energy_budget,
          "lower tightness gives smaller budget");

    cout << endl << "All tests passed" << endl;
    return 0;
}