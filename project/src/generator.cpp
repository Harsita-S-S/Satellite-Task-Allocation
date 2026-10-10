#include "generator.hpp"
#include <random>
#include <algorithm>
#include <stdexcept>

Instance generate_instance(int num_tasks, int num_sats, unsigned seed, double tightness) {
    if (num_sats <= 0 || tightness <= 0) {
        throw std::invalid_argument("Invalid number of satellites or tightness");
    }

    Instance inst;
    inst.seed = seed;
    
    std::mt19937 gen(seed);
    
    std::uniform_real_distribution<double> value_dist(10.0, 100.0);
    std::uniform_real_distribution<double> duration_dist(1.0, 10.0);
    std::uniform_real_distribution<double> deadline_dist(50.0, 200.0);
    std::uniform_real_distribution<double> energy_cost_dist(1.0, 5.0);
    std::uniform_real_distribution<double> storage_cost_dist(5.0, 20.0);
    std::uniform_int_distribution<int> cap_dist(1, 5);
    
    double total_energy = 0.0;
    double total_storage = 0.0;
    
    for (int i = 0; i < num_tasks; i++) {
        Task t;
        t.id = i;
        t.value = value_dist(gen);
        t.deadline = deadline_dist(gen);
        t.duration = duration_dist(gen);
        t.energy_cost = energy_cost_dist(gen);
        t.storage_cost = storage_cost_dist(gen);
        t.required_cap = cap_dist(gen);
        
        total_energy = total_energy + t.energy_cost;
        total_storage = total_storage + t.storage_cost;
        
        inst.tasks.push_back(t);
    }
    
    double sat_energy = (total_energy / num_sats) * tightness;
    double sat_storage = (total_storage / num_sats) * tightness;
    
    std::uniform_real_distribution<double> window_start_dist(0.0, 100.0);
    std::uniform_real_distribution<double> window_len_dist(20.0, 50.0);
    std::uniform_int_distribution<int> num_caps_dist(1, 3);
    
    for (int i = 0; i < num_sats; i++) {
        Satellite s;
        s.id = i;
        s.energy_budget = sat_energy;
        s.storage_cap = sat_storage;
        
        int num_caps = num_caps_dist(gen);
        for (int j = 0; j < num_caps; j++) {
            int cap = cap_dist(gen);
            s.capabilities.insert(cap);
        }
        
        for (int j = 0; j < 2; j++) {
            double start = window_start_dist(gen);
            double length = window_len_dist(gen);
            s.windows.push_back(std::make_pair(start, start + length));
        }
        
        std::sort(s.windows.begin(), s.windows.end());
        if (s.windows.size() > 1 && s.windows[1].first <= s.windows[0].second) {
            s.windows[0].second = std::max(s.windows[0].second, s.windows[1].second);
            s.windows.pop_back();
        }
        
        inst.satellites.push_back(s);
    }
    
    // Guarantee every capability ID (1 to 5) is covered by at least one satellite
    for (int cap = 1; cap <= 5; cap++) {
        bool covered = false;
        for (int i = 0; i < num_sats; i++) {
            if (inst.satellites[i].capabilities.count(cap) > 0) {
                covered = true;
                break;
            }
        }
        if (covered == false) {
            std::uniform_int_distribution<int> sat_dist(0, num_sats - 1);
            int random_sat = sat_dist(gen);
            inst.satellites[random_sat].capabilities.insert(cap);
        }
    }
    
    return inst;
}
