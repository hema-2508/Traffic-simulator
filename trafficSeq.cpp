// traffic_simulation_sequential_baseline.cpp
// Compile: g++ traffic_simulation_sequential_baseline.cpp -o traffic_seq
// Run: ./traffic_seq

#include <iostream>
#include <vector>
#include <queue>
#include <random>
#include <cmath>
#include <iomanip>
#include <algorithm>
#include <cstring>
#include <ctime>

using namespace std;

// Time slot definitions
enum TimeSlot {
    MORNING_RUSH,    // 8-10 AM
    AFTERNOON,       // 2-3 PM
    EVENING_RUSH     // 6-8 PM
};

// Vehicle structure
struct Vehicle {
    int id;
    int current_road;
    double position;          // Position on current road (meters)
    double speed;             // km/h
    double total_travel_time;
    double total_wait_time;
    bool waiting_at_signal;
    vector<int> route;        // Planned route through network
    int route_index;
    bool completed;
    
    Vehicle(int vid, int road, vector<int> r) : 
        id(vid), current_road(road), position(0.0), speed(0.0),
        total_travel_time(0.0), total_wait_time(0.0), 
        waiting_at_signal(false), route(r), route_index(0),
        completed(false) {}
};

// Road structure
struct Road {
    int id;
    double length;              // meters
    double speed_limit;         // km/h (FIXED - NO DYNAMIC ADJUSTMENT)
    vector<Vehicle*> vehicles;
    double density;             // vehicles per km
    int from_intersection;
    int to_intersection;
    
    Road(int rid, double len, double speed, int from, int to) :
        id(rid), length(len), speed_limit(speed), 
        density(0.0), from_intersection(from), to_intersection(to) {}
    
    void update_density() {
        density = (vehicles.size() * 1000.0) / length; // vehicles per km
    }
};

// Traffic Signal structure (FIXED TIMING - NO OPTIMIZATION)
struct TrafficSignal {
    int intersection_id;
    bool is_green;
    double green_duration;      // FIXED at 30 seconds
    double red_duration;        // FIXED at 30 seconds
    double current_timer;
    
    TrafficSignal(int id) :
        intersection_id(id), is_green(true), 
        green_duration(30.0), red_duration(30.0),
        current_timer(0.0) {}
    
    void update(double dt) {
        current_timer += dt;
        if (is_green && current_timer >= green_duration) {
            is_green = false;
            current_timer = 0.0;
        } else if (!is_green && current_timer >= red_duration) {
            is_green = true;
            current_timer = 0.0;
        }
    }
};

// Traffic Network class (SEQUENTIAL VERSION)
class TrafficNetwork {
private:
    vector<Road*> roads;
    vector<TrafficSignal*> signals;
    vector<Vehicle*> all_vehicles;
    int num_intersections;
    TimeSlot current_time_slot;
    double simulation_time;
    int vehicle_id_counter;
    
    // Statistics
    double total_travel_time;
    double total_wait_time;
    int completed_vehicles;
    double total_queue_length;
    int queue_samples;
    
public:
    TrafficNetwork(int num_inter) : 
        num_intersections(num_inter), 
        current_time_slot(MORNING_RUSH),
        simulation_time(0.0),
        vehicle_id_counter(0),
        total_travel_time(0.0),
        total_wait_time(0.0),
        completed_vehicles(0),
        total_queue_length(0.0),
        queue_samples(0) {
        
        initialize_network();
    }
    
    ~TrafficNetwork() {
        for (auto r : roads) delete r;
        for (auto s : signals) delete s;
        for (auto v : all_vehicles) delete v;
    }
    
    void initialize_network() {
        // Same network structure - 4 intersections, 8 roads
        // Roads in METERS
        
        roads.push_back(new Road(0, 2000.0, 50.0, 0, 1)); // Main road 1
        roads.push_back(new Road(1, 2000.0, 50.0, 1, 0)); // Return
        roads.push_back(new Road(2, 1500.0, 40.0, 1, 2)); // Main road 2
        roads.push_back(new Road(3, 1500.0, 40.0, 2, 1)); // Return
        roads.push_back(new Road(4, 2500.0, 60.0, 2, 3)); // Highway
        roads.push_back(new Road(5, 2500.0, 60.0, 3, 2)); // Return
        roads.push_back(new Road(6, 1000.0, 30.0, 0, 3)); // Side road
        roads.push_back(new Road(7, 1000.0, 30.0, 3, 0)); // Return
        
        // Traffic signals with FIXED timing (NO OPTIMIZATION)
        for (int i = 0; i < num_intersections; i++) {
            signals.push_back(new TrafficSignal(i));
        }
    }
    
    void set_time_slot(TimeSlot slot) {
        current_time_slot = slot;
    }
    
    int get_vehicle_arrival_rate() {
        switch(current_time_slot) {
            case MORNING_RUSH: return 50;   
            case AFTERNOON: return 20;      
            case EVENING_RUSH: return 60;  
            default: return 30;
        }
    }
    
    // Generate random route through network
    vector<int> generate_route() {
        vector<int> route;
        int num_roads = 2 + rand() % 3; // 2-4 roads in route
        
        for (int i = 0; i < num_roads; i++) {
            route.push_back(rand() % roads.size());
        }
        return route;
    }
    
    // SEQUENTIAL VEHICLE GENERATION (NO PARALLELIZATION)
    void generate_vehicles(int num_vehicles) {
        // Sequential loop - no #pragma omp
        for (int i = 0; i < num_vehicles; i++) {
            int start_road = rand() % roads.size();
            vector<int> route = generate_route();
            
            Vehicle* v = new Vehicle(vehicle_id_counter++, start_road, route);
            roads[v->current_road]->vehicles.push_back(v);
            all_vehicles.push_back(v);
        }
    }
    
    // SEQUENTIAL DENSITY UPDATE (NO PARALLELIZATION)
    void update_road_densities() {
        // Sequential loop - no #pragma omp
        for (size_t i = 0; i < roads.size(); i++) {
            roads[i]->update_density();
        }
    }
    
    // FIXED SIGNAL UPDATE (NO OPTIMIZATION)
    // Signals just alternate at fixed 30s intervals
    // NO density-based adjustments
    // NO time-of-day optimization
    // NO speed regulation
    void update_signals(double dt) {
        // Sequential loop - no #pragma omp
        for (size_t i = 0; i < signals.size(); i++) {
            signals[i]->update(dt);
        }
        // That's it - no optimization logic!
    }
    
    // SEQUENTIAL VEHICLE MOVEMENT (NO PARALLELIZATION)
    void simulate_vehicles(double dt) {
        // Sequential loop - no #pragma omp
        for (size_t i = 0; i < roads.size(); i++) {
            Road* road = roads[i];
            
            // Sequential vehicle processing
            for (auto vehicle : road->vehicles) {
                if (vehicle->completed) continue;
                
                // Check if at end of road
                bool at_intersection = (vehicle->position >= road->length);
                
                if (at_intersection) {
                    TrafficSignal* signal = signals[road->to_intersection];
                    
                    if (!signal->is_green) {
                        // RED SIGNAL: Wait
                        vehicle->waiting_at_signal = true;
                        vehicle->total_wait_time += dt;
                        vehicle->speed = 0.0;
                    } else {
                        // GREEN SIGNAL: Move to next road
                        vehicle->waiting_at_signal = false;
                        vehicle->route_index++;
                        
                        if (vehicle->route_index >= vehicle->route.size()) {
                            // Completed route
                            vehicle->completed = true;
                        } else {
                            // Move to next road
                            vehicle->current_road = vehicle->route[vehicle->route_index];
                            vehicle->position = 0.0;
                        }
                    }
                } else {
                    // Vehicle moving on road
                    vehicle->waiting_at_signal = false;
                    
                    // FIXED SPEED - no dynamic adjustment
                    vehicle->speed = road->speed_limit;
                    
                    // Simple congestion slowdown
                    if (road->density > 10.0) {
                        vehicle->speed *= 0.5; // Basic slowdown
                    }
                    
                    // Update position (convert km/h to m/s)
                    vehicle->position += (vehicle->speed * 1000.0 / 3600.0) * dt;
                    vehicle->total_travel_time += dt;
                }
            }
        }
    }
    
    // SEQUENTIAL: Remove completed vehicles
    void remove_completed_vehicles() {
        for (auto road : roads) {
            auto it = road->vehicles.begin();
            while (it != road->vehicles.end()) {
                if ((*it)->completed) {
                    total_travel_time += (*it)->total_travel_time;
                    total_wait_time += (*it)->total_wait_time;
                    completed_vehicles++;
                    
                    it = road->vehicles.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }
    
    // SEQUENTIAL STATISTICS CALCULATION (NO PARALLELIZATION)
    void calculate_statistics(double& avg_travel, double& avg_wait, 
                             double& avg_queue, double& throughput) {
        
        double total_queue = 0.0;
        
        // Sequential loop - no #pragma omp reduction
        for (size_t i = 0; i < roads.size(); i++) {
            total_queue += roads[i]->vehicles.size();
        }
        
        avg_travel = (completed_vehicles > 0) ? 
                     total_travel_time / completed_vehicles : 0.0;
        avg_wait = (completed_vehicles > 0) ? 
                   total_wait_time / completed_vehicles : 0.0;
        avg_queue = total_queue / roads.size();
        throughput = (simulation_time > 0) ? 
                     (completed_vehicles / (simulation_time / 3600.0)) : 0.0;
        
        // Track queue length over time
        total_queue_length += avg_queue;
        queue_samples++;
    }
    
    // Main simulation loop - FULLY SEQUENTIAL
    void run_simulation(double duration_seconds, double dt) {
        double time = 0.0;
        int step = 0;
        
        while (time < duration_seconds) {
            // Generate vehicles periodically
            if (step % 10 == 0) {
                int num_to_generate = get_vehicle_arrival_rate() / 10;
                generate_vehicles(num_to_generate);
            }
            
            // Core simulation steps - ALL SEQUENTIAL
            update_road_densities();
            update_signals(dt);        // NO optimization
            simulate_vehicles(dt);
            remove_completed_vehicles();
            
            time += dt;
            simulation_time = time;
            step++;
        }
    }
    
    void print_statistics(const string& label) {
        double avg_travel, avg_wait, avg_queue, throughput;
        calculate_statistics(avg_travel, avg_wait, avg_queue, throughput);
        
        cout << "\n========== " << label << " ==========\n";
        cout << fixed << setprecision(2);
        cout << "✓ Completed Vehicles: " << completed_vehicles << "\n";
        cout << "✓ Average Travel Time: " << avg_travel << " seconds\n";
        cout << "✓ Average Wait Time: " << avg_wait << " seconds\n";
        cout << "✓ Average Queue Length: " << avg_queue << " vehicles/road\n";
        cout << "✓ Throughput: " << throughput << " vehicles/hour\n";
        
        // Calculate congestion
        double avg_queue_overall = (queue_samples > 0) ? 
                                   total_queue_length / queue_samples : 0.0;
        
        cout << "\n📊 Road Network Status:\n";
        cout << "   Average Queue (overall): " << avg_queue_overall << " vehicles\n";
        
        cout << "\n🚦 Signal Status (FIXED - NO OPTIMIZATION):\n";
        for (auto signal : signals) {
            cout << "   Intersection " << signal->intersection_id 
                 << ": Green=30s, Red=30s (FIXED)\n";
        }
        
        cout << "\n🚗 Road Conditions:\n";
        for (auto road : roads) {
            cout << "   Road " << road->id << ": Density=" << road->density 
                 << " veh/km, Speed=" << road->speed_limit << " km/h (FIXED)"
                 << " (" << road->vehicles.size() << " vehicles)\n";
        }
        
        cout << "\n⚠️  BASELINE VERSION LIMITATIONS:\n";
        cout << "   ❌ NO parallelization (single thread)\n";
        cout << "   ❌ Fixed signal timing (30s/30s)\n";
        cout << "   ❌ NO density-based optimization\n";
        cout << "   ❌ NO dynamic speed adjustment\n";
        cout << "   ❌ NO time-of-day adaptation\n";
    }
};

// Timing function
double get_time() {
    return (double)clock() / CLOCKS_PER_SEC;
}

int main() {
    cout << "╔═══════════════════════════════════════════════════════════════╗\n";
    cout << "║        SEQUENTIAL BASELINE TRAFFIC SIMULATION                 ║\n";
    cout << "║       No Parallelization | No Signal Optimization             ║\n";
    cout << "╚═══════════════════════════════════════════════════════════════╝\n";
    
    srand(time(NULL));
    
    // Same duration as optimized version for comparison
    double simulation_duration = 1800.0; // 30 minutes
    double dt = 1.0; 
    
    TimeSlot time_slots[] = {MORNING_RUSH, AFTERNOON, EVENING_RUSH};
    string time_labels[] = {
        "MORNING RUSH (8-10 AM) - High Density", 
        "AFTERNOON (2-3 PM) - Medium Density", 
        "EVENING RUSH (6-8 PM) - High Density"
    };
    
    cout << "\n\n▶▶▶ SEQUENTIAL TRAFFIC SIMULATION (BASELINE) ◀◀◀\n";
    cout << "    (Fixed signals, no optimization, single thread)\n";
    
    double total_execution_time = 0.0;
    
    for (int i = 0; i < 3; i++) {
        TrafficNetwork network(4);
        network.set_time_slot(time_slots[i]);
        
        cout << "\n\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
        cout << "  📍 SIMULATING: " << time_labels[i] << "\n";
        cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
        
        double start_time = get_time();
        network.run_simulation(simulation_duration, dt);
        double end_time = get_time();
        
        double elapsed = end_time - start_time;
        total_execution_time += elapsed;
        
        network.print_statistics(time_labels[i]);
        cout << "\n⏱️  Execution Time: " << elapsed << " seconds\n";
        
        // Show what's NOT happening
        cout << "\n❌ NO OPTIMIZATION:\n";
        cout << "   • Signals remain at fixed 30s/30s\n";
        cout << "   • Speed limits never adjust\n";
        cout << "   • No time-of-day adaptation\n";
        cout << "   • All processing sequential\n";
    }
    
    cout << "\n\n╔═══════════════════════════════════════════════════════════════╗\n";
    cout << "║              SEQUENTIAL BASELINE SUMMARY                      ║\n";
    cout << "╚═══════════════════════════════════════════════════════════════╝\n";
    
    cout << "\n📊 Total Execution Time: " << total_execution_time << " seconds\n";
    
    cout << "\n🔴 BASELINE CHARACTERISTICS:\n";
    cout << "   • Single-threaded execution\n";
    cout << "   • Fixed signal timing (no adaptation)\n";
    cout << "   • No density-based optimization\n";
    cout << "   • No speed regulation\n";
    cout << "   • Longer wait times expected\n";
    cout << "   • Higher congestion expected\n";
    cout << "   • Slower overall execution\n";
    
    cout << "\n💡 USE THIS AS BASELINE TO COMPARE WITH:\n";
    cout << "   ✓ Parallel optimized version\n";
    cout << "   ✓ Shows benefit of parallelization\n";
    cout << "   ✓ Shows benefit of signal optimization\n";
    cout << "   ✓ Shows benefit of time-dependent control\n";
    
    cout << "\n\n╔═══════════════════════════════════════════════════════════════╗\n";
    cout << "║                    SIMULATION COMPLETE                        ║\n";
    cout << "╚═══════════════════════════════════════════════════════════════╝\n\n";
    
    return 0;
}