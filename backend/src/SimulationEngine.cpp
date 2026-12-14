/* #include "SimulationEngine.hpp"
#include "NetworkGraph.hpp"
#include <iostream>
#include <chrono>
#include <thread>

namespace SimulationEngine {
    std::unordered_map<std::string, std::shared_ptr<Train>> active_trains;
    std::vector<std::thread> train_threads;

        // Benchmarking counters
    std::atomic<int> total_spawned{0};
    std::atomic<int> active_threads{0};
    std::atomic<int> peak_active_threads{0};
    std::atomic<int> total_completed{0};

    std::atomic<int> in_transit{0};
    std::atomic<int> peak_in_transit{0};
    std::atomic<int> total_tcas{0};
    
    std::atomic<bool> global_estop(false);
    std::atomic<bool> is_paused(true); 
    std::atomic<bool> master_clock_running(false);
    std::atomic<int> sim_time_mins(0);


        void updatePeak(std::atomic<int>& peak, int current) {
        int previous = peak.load();

        while (current > previous &&
               !peak.compare_exchange_weak(previous, current)) {
        }
    }

        struct ActiveThreadGuard {
        ActiveThreadGuard() {
            int current = ++active_threads;
            updatePeak(peak_active_threads, current);
        }

        ~ActiveThreadGuard() {
            --active_threads;
        }
    };

    struct TransitGuard {
        TransitGuard() {
            int current = ++in_transit;
            updatePeak(peak_in_transit, current);
        }

        ~TransitGuard() {
            --in_transit;
        }
    };

    void toggleSimulation() {
        is_paused = !is_paused;
        if (!master_clock_running) {
            master_clock_running = true;
            std::thread([]() {
                while (true) {
                    if (!is_paused && !global_estop) {
                        std::this_thread::sleep_for(std::chrono::seconds(1));
                        if (!is_paused) sim_time_mins++; 
                        if (sim_time_mins >= 1440) sim_time_mins = 0; // Midnight loop
                    } else {
                        std::this_thread::sleep_for(std::chrono::milliseconds(200));
                    }
                }
            }).detach();
        }
    }

   void resetSimulation() {
    // 1. Pause the simulation.
    is_paused = true;

    // 2. Signal every active train to abort.
    {
        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);

        for (auto& pair : active_trains) {
            pair.second->is_aborted = true;
        }
    }

    // 3. Wait for every train thread to actually terminate.
    // Do not hold graph_mutex while joining: train threads need it
    // to finish their cleanup.
    for (auto& thread : train_threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }

    train_threads.clear();

    // 4. Clear simulation state and reset benchmark counters.
    {
        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);

        active_trains.clear();

        total_spawned = 0;
        total_completed = 0;
        peak_active_threads = 0;
        in_transit = 0;
        peak_in_transit = 0;
        total_tcas = 0;

        sim_time_mins = 0;
        global_estop = false;
    }

    std::cout << "\n[SYSTEM] === RESET COMPLETE ===\n";
}

    void trainThreadFunction(std::shared_ptr<Train> train) {

         ActiveThreadGuard active_guard;
        // Wait for scheduled time
        while (is_paused || global_estop) {
            if (train->is_aborted) return;

            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        
        if (train->is_aborted) return;
        std::cout << "\n[ENGINE] CLOCK HIT! Train " << train->id << " is now DEPARTING at Min " << sim_time_mins << "!\n";
        train->has_departed = true;

        for (size_t i = 1; i < train->route.size(); ++i) {
            while (is_paused || global_estop) { 
                if (train->is_aborted) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(200)); 
            }
            if (train->is_aborted) return;

           std::string next_station = train->route[i];
            
            // STRICT DIRECTIONAL TRACKING
            std::string track_id = train->current_location + "-" + next_station;
            
            bool track_broken = false;
            {
                std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                if (NetworkGraph::tracks.count(track_id) && NetworkGraph::tracks[track_id]->is_broken) track_broken = true;
            }

            if (track_broken) {
                std::vector<std::string> new_route = NetworkGraph::calculateShortestPath(train->current_location, train->route.back());
                if (new_route.size() < 2) break; 
                train->route = new_route;
                i = 0; 
                continue; 
            }

            std::shared_ptr<TrackSegment> target_track = nullptr;
            {
                std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                if (NetworkGraph::tracks.count(track_id)) target_track = NetworkGraph::tracks[track_id];
            }

            if (target_track) {
                // --- PREDICTION ENGINE & YARD INTERLOCKING ---
                while (true) {
                    if (train->is_aborted) return;
                    while (is_paused || global_estop) std::this_thread::sleep_for(std::chrono::milliseconds(200));

                    bool must_yield = false;
                    
                    // 1. Look-Ahead Priority Scan
                    {
                        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                        for (const auto& pair : active_trains) {
                            auto other = pair.second;
                            if (other->id == train->id || !other->has_departed || other->is_aborted) continue;
                            
                            // If the other train has a HIGHER priority (lower number)
                            if (other->priority < train->priority) {
                                // Is it at my station?
                                if (other->current_location == train->current_location) must_yield = true;
                                else if (other->current_location.find("-") != std::string::npos) {
                                    // Is it on the track on final approach to my station?
                                    std::string approaching_dest = other->current_location.substr(other->current_location.find("-") + 1);
                                    if (approaching_dest == train->current_location) must_yield = true;
                                }
                            }
                        }
                    }

                    // 2. Deadlock Resolution
                    if (must_yield) {
    total_tcas++;
    train->state = "YARD";
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    continue;
}

if (!target_track->segment_lock.try_lock()) {
    total_tcas++;
    train->state = "YARD";
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    continue;
}

                    // 3. Clearance Granted! Proceed onto Main Line.
                    train->state = "MOVING";
                    std::unique_lock<std::mutex> track_lock(target_track->segment_lock, std::adopt_lock); 
                    TransitGuard transit_guard;// Safely inherit the try_lock
                    train->current_location = target_track->id;
                    
                    int speed_ms = (train->type == "Express") ? 7000 : (train->type == "Freight") ? 18000 : 12000; 
                    int elapsed = 0;
                    while (elapsed < speed_ms) {
                        if (train->is_aborted) return; 
                        while (is_paused || global_estop) {
                            if (train->is_aborted) return;
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        elapsed += 50;
                    }
                    break; // Escapes the Prediction loop when track is completed
                }
            }
            train->current_location = next_station;
        }

        if (!train->is_aborted) {
    bool completed = (train->current_location == train->route.back());

    if (completed) {
        total_completed++;
    }

    {
        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
        active_trains.erase(train->id);
    }

    std::cout << "\n[BENCHMARK]"
              << " Spawned: " << total_spawned.load()
              << " | Completed: " << total_completed.load()
              << " | Active workers: " << active_threads.load()
              << " | Peak active workers: " << peak_active_threads.load()
              << " | Peak trains holding tracks: " << peak_in_transit.load()
              << " | Yard-yield events: " << total_tcas.load()
              << std::endl;
}
    }

    void spawnTrain(std::string id, std::string type, int priority, std::vector<std::string> route, int sched_time_mins) {
        auto train = std::make_shared<Train>(id, type, priority, route, sched_time_mins);
        active_trains[id] = train;
        train_threads.emplace_back(std::thread(trainThreadFunction, train));
total_spawned++;
    }
} */

#include "SimulationEngine.hpp"
#include "NetworkGraph.hpp"
#include <iostream>
#include <chrono>
#include <thread>

namespace SimulationEngine {
    std::unordered_map<std::string, std::shared_ptr<Train>> active_trains;
    std::vector<std::thread> train_threads;
    
    std::atomic<bool> global_estop(false);
    std::atomic<bool> is_paused(true); 
    std::atomic<bool> master_clock_running(false);
    std::atomic<int> sim_time_mins(0);

    void toggleSimulation() {
        is_paused = !is_paused;
        if (!master_clock_running) {
            master_clock_running = true;
            std::thread([]() {
                while (true) {
                    if (!is_paused && !global_estop) {
                        std::this_thread::sleep_for(std::chrono::seconds(1));
                        if (!is_paused) sim_time_mins++; 
                        if (sim_time_mins >= 1440) sim_time_mins = 0; // Midnight loop
                    } else {
                        std::this_thread::sleep_for(std::chrono::milliseconds(200));
                    }
                }
            }).detach();
        }
    }

    void resetSimulation() {
        is_paused = true;
        // 1. Tell all trains to abort their missions
        for (auto& pair : active_trains) { pair.second->is_aborted = true; }
        
        // 2. Wait exactly 300ms for threads to see the abort signal and drop their mutex locks!
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        
        // 3. Safely wipe the board
        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
        active_trains.clear();
        sim_time_mins = 0;
        global_estop = false;
        std::cout << "\n[SYSTEM] === NUCLEAR RESET COMPLETE ===\n";
    }

    void trainThreadFunction(std::shared_ptr<Train> train) {
        // Wait for scheduled time
        while (is_paused || sim_time_mins < train->scheduled_time_mins) {
            if (train->is_aborted) return; // Self-Destruct
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        
        if (train->is_aborted) return;
        std::cout << "\n[ENGINE] CLOCK HIT! Train " << train->id << " is now DEPARTING at Min " << sim_time_mins << "!\n";
        train->has_departed = true;

        for (size_t i = 1; i < train->route.size(); ++i) {
            while (is_paused || global_estop) { 
                if (train->is_aborted) return;
                std::this_thread::sleep_for(std::chrono::milliseconds(200)); 
            }
            if (train->is_aborted) return;

            std::string next_station = train->route[i];
            std::string track_id = train->current_location + "-" + next_station;
            
            // --- THE FIX: STATION HALT LOOP ---
            while (true) {
                if (train->is_aborted) return;
                while (is_paused || global_estop) std::this_thread::sleep_for(std::chrono::milliseconds(100));

                bool track_broken = false;
                bool track_has_animals = false;
                {
                    std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                    if (NetworkGraph::tracks.count(track_id)) {
                        if (NetworkGraph::tracks[track_id]->is_broken) track_broken = true;
                        if (NetworkGraph::tracks[track_id]->has_animals) track_has_animals = true;
                    }
                }

                // If animals are ahead, SLEEP AT THE STATION and check again!
                if (track_has_animals) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    continue; // Loops back to the top of the while(true)
                }

                // If track is broken, recalculate route
                if (track_broken) {
                    std::vector<std::string> new_route = NetworkGraph::calculateShortestPath(train->current_location, train->route.back());
                    if (new_route.size() < 2) break; 
                    train->route = new_route;
                    i = 0; // Restart routing
                    break; // Escapes the halt loop to restart outer loop
                }

                break; // Track is perfectly clear, escape loop and proceed!
            }
            if (i == 0) continue; // Route was recalculated

            std::shared_ptr<TrackSegment> target_track = nullptr;
            {
                std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                if (NetworkGraph::tracks.count(track_id)) target_track = NetworkGraph::tracks[track_id];
            }

            if (target_track) {
                // --- THE KAVACH/TCAS SENSOR ---
                // We use unique_lock with defer_lock so we can "test" the track first
                std::unique_lock<std::mutex> track_lock(target_track->segment_lock, std::defer_lock);
                
                // If try_lock() fails, another train is ALREADY on this track!
                if (!track_lock.try_lock()) {
                    train->status = "TCAS_ACTIVE"; // Trigger the UI Alert!
                    track_lock.lock();             // Now safely wait for the track to clear
                }
                
                train->status = "IN_TRANSIT";      // Track is clear, proceed!
                train->current_location = target_track->id;
                
                // DYNAMIC RADAR LOOP
                int elapsed = 0;
                while (true) {
                    if (train->is_aborted) return; 
                    while (is_paused || global_estop) {
                        if (train->is_aborted) return;
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    }
                    
                    // 1. Calculate normal speed based on train type
                    int current_target_speed = 12000;
                    if (train->type == "Express") current_target_speed = 7000; 
                    else if (train->type == "Freight") current_target_speed = 18000; 

                    // 2. Scan for Elephants! (WITH SAFE MEMORY LOCK)
                    while (true) {
                        bool is_blocked = false;
                        {
                            std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                            is_blocked = target_track->has_animals;
                        }
                        
                        if (!is_blocked) break; // Track is clear!

                        if (train->is_aborted) return;
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    }
                    
                    // Look Ahead Brakes (Slightly slow down if NEXT track has animals)
                    if (i + 1 < train->route.size()) {
                        std::string next_track_id = train->route[i] + "-" + train->route[i+1];
                        std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
                        if (NetworkGraph::tracks.count(next_track_id) && NetworkGraph::tracks[next_track_id]->has_animals) {
                            current_target_speed *= 2; 
                        }
                    }

                    // 3. Move the Train Forward
                    train->current_speed = current_target_speed / 1000; 
                    if (elapsed >= current_target_speed) break; // Track completed!
                    
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    elapsed += 50;
                }
            }
            train->current_location = next_station;
        }

        if (!train->is_aborted) {
            std::lock_guard<std::mutex> lock(NetworkGraph::graph_mutex);
            active_trains.erase(train->id);
        }
    }

    void spawnTrain(std::string id, std::string type, int priority, std::vector<std::string> route, int sched_time_mins) {
        auto train = std::make_shared<Train>(id, type, priority, route, sched_time_mins);
        active_trains[id] = train;
        train_threads.emplace_back(std::thread(trainThreadFunction, train));
    }
}