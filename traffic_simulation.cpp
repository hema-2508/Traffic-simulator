// traffic_simulation.cpp
// Compile: g++ -fopenmp traffic_simulation.cpp -o traffic_sim
// Run: ./traffic_sim

#include <iostream>
#include <vector>
#include <queue>
#include <random>
#include <cmath>
#include <omp.h>
#include <iomanip>
#include <algorithm>
#include <cstring>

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
    double position;          // Position on current road (0 to road_length)
    double speed;
    double total_travel_time;
    double total_wait_time;
    bool waiting_at_signal;
    int destination_road;
    
    Vehicle(int vid, int road, int dest) : 
        id(vid), current_road(road), position(0.0), speed(0.0),
        total_travel_time(0.0), total_wait_time(0.0), 
        waiting_at_signal(false), destination_road(dest) {}
};

// Road structure
struct Road {
    int id;
    double length;              // km
    double speed_limit;         // km/h
    double current_speed_limit; // Dynamic speed limit
    vector<Vehicle*> vehicles;
    double density;             // vehicles per km
    int from_intersection;
    int to_intersection;
    
    Road(int rid, double len, double speed, int from, int to) :
        id(rid), length(len), speed_limit(speed), 
        current_speed_limit(speed), density(0.0),
        from_intersection(from), to_intersection(to) {}
    
    void update_density() {
        density = vehicles.size() / length;
    }
};

// Traffic Signal structure
struct TrafficSignal {
    int intersection_id;
    bool is_green;
    double green_duration;      // seconds
    double red_duration;        // seconds
    double current_timer;
    double base_green_duration;
    double base_red_duration;
    
    TrafficSignal(int id, double green, double red) :
        intersection_id(id), is_green(true), 
        green_duration(green), red_duration(red),
        current_timer(0.0), base_green_duration(green),
        base_red_duration(red) {}
    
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

// Traffic Network class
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
    vector<double> queue_lengths;
    
public:
    TrafficNetwork(int num_inter) : 
        num_intersections(num_inter), 
        current_time_slot(MORNING_RUSH),
        simulation_time(0.0),
        vehicle_id_counter(0),
        total_travel_time(0.0),
        total_wait_time(0.0),
        completed_vehicles(0) {
        
        initialize_network();
    }
    
    ~TrafficNetwork() {
        for (auto r : roads) delete r;
        for (auto s : signals) delete s;
        for (auto v : all_vehicles) delete v;
    }
    
    void initialize_network() {
        // Create a sample network (Basavanagudi-like road network)
        // 4 intersections, 8 roads (bidirectional connections)
        
        // Roads: (id, length_km, speed_limit_kmh, from, to)
        roads.push_back(new Road(0, 2.0, 50.0, 0, 1)); // Main road segment 1
        roads.push_back(new Road(1, 2.0, 50.0, 1, 0)); // Return
        roads.push_back(new Road(2, 1.5, 40.0, 1, 2)); // Main road segment 2
        roads.push_back(new Road(3, 1.5, 40.0, 2, 1)); // Return
        roads.push_back(new Road(4, 2.5, 60.0, 2, 3)); // Highway segment
        roads.push_back(new Road(5, 2.5, 60.0, 3, 2)); // Return
        roads.push_back(new Road(6, 1.0, 30.0, 0, 3)); // Side road
        roads.push_back(new Road(7, 1.0, 30.0, 3, 0)); // Return
        
        // Traffic signals at each intersection
        for (int i = 0; i < num_intersections; i++) {
            signals.push_back(new TrafficSignal(i, 30.0, 30.0)); // 30s green, 30s red
        }
    }
    
    void set_time_slot(TimeSlot slot) {
        current_time_slot = slot;
    }
    
    int get_vehicle_arrival_rate() {
        switch(current_time_slot) {
            case MORNING_RUSH: return 100;   // High density
            case AFTERNOON: return 40;       // Medium density
            case EVENING_RUSH: return 120;   // Very high density
            default: return 50;
        }
    }
    
    // PARALLEL VEHICLE GENERATION
    void generate_vehicles(int num_vehicles) {
        vector<Vehicle*> new_vehicles(num_vehicles);
        
        #pragma omp parallel for
        for (int i = 0; i < num_vehicles; i++) {
            int road_id = rand() % roads.size();
            int dest_road = rand() % roads.size();
            
            #pragma omp critical
            {
                new_vehicles[i] = new Vehicle(vehicle_id_counter++, road_id, dest_road);
            }
        }
        
        // Add to roads
        for (auto v : new_vehicles) {
            roads[v->current_road]->vehicles.push_back(v);
            all_vehicles.push_back(v);
        }
    }
    
    // PARALLEL DENSITY UPDATE
    void update_road_densities() {
        #pragma omp parallel for
        for (size_t i = 0; i < roads.size(); i++) {
            roads[i]->update_density();
        }
    }
    
    // PARALLEL SIGNAL OPTIMIZATION (Time-dependent)
    void optimize_signals(double dt) {
        #pragma omp parallel for
        for (size_t i = 0; i < signals.size(); i++) {
            // Calculate average density of roads connected to this intersection
            double avg_density = 0.0;
            int count = 0;
            
            for (auto road : roads) {
                if (road->to_intersection == signals[i]->intersection_id) {
                    avg_density += road->density;
                    count++;
                }
            }
            
            if (count > 0) {
                avg_density /= count;
            }
            
            // Time-dependent optimization
            double density_threshold_high = 0.0;
            double density_threshold_low = 0.0;
            
            switch(current_time_slot) {
                case MORNING_RUSH:
                    density_threshold_high = 8.0;
                    density_threshold_low = 3.0;
                    break;
                case AFTERNOON:
                    density_threshold_high = 5.0;
                    density_threshold_low = 2.0;
                    break;
                case EVENING_RUSH:
                    density_threshold_high = 10.0;
                    density_threshold_low = 4.0;
                    break;
            }
            
            // Adjust signal timing based on density
            if (avg_density > density_threshold_high) {
                // High density: increase green time
                signals[i]->green_duration = signals[i]->base_green_duration * 1.5;
                signals[i]->red_duration = signals[i]->base_red_duration * 0.7;
            } else if (avg_density < density_threshold_low) {
                // Low density: reduce green time
                signals[i]->green_duration = signals[i]->base_green_duration * 0.8;
                signals[i]->red_duration = signals[i]->base_red_duration * 1.2;
            } else {
                // Medium density: balanced timing
                signals[i]->green_duration = signals[i]->base_green_duration;
                signals[i]->red_duration = signals[i]->base_red_duration;
            }
            
            // Update signal state
            signals[i]->update(dt);
            
            // Speed regulation based on density
            for (auto road : roads) {
                if (road->to_intersection == signals[i]->intersection_id) {
                    if (avg_density > density_threshold_high) {
                        // High density: reduce speed
                        road->current_speed_limit = road->speed_limit * 0.6;
                    } else if (avg_density < density_threshold_low) {
                        // Low density: allow higher speed
                        road->current_speed_limit = road->speed_limit;
                    } else {
                        // Medium density: moderate speed
                        road->current_speed_limit = road->speed_limit * 0.8;
                    }
                }
            }
        }
    }
    
    // PARALLEL VEHICLE MOVEMENT SIMULATION
    void simulate_vehicles(double dt) {
        #pragma omp parallel for schedule(dynamic)
        for (size_t i = 0; i < roads.size(); i++) {
            Road* road = roads[i];
            
            for (auto vehicle : road->vehicles) {
                // Check if at intersection
                bool at_intersection = (vehicle->position >= road->length);
                
                if (at_intersection) {
                    // Check signal status
                    TrafficSignal* signal = signals[road->to_intersection];
                    
                    if (!signal->is_green) {
                        // Red signal: vehicle waits
                        vehicle->waiting_at_signal = true;
                        vehicle->total_wait_time += dt;
                        vehicle->speed = 0.0;
                    } else {
                        // Green signal: vehicle can proceed
                        vehicle->waiting_at_signal = false;
                        // Move to next road (simplified)
                        vehicle->position = 0.0;
                    }
                } else {
                    // Vehicle moving on road
                    vehicle->waiting_at_signal = false;
                    
                    // Speed based on current road speed limit and density
                    double target_speed = road->current_speed_limit;
                    
                    // Reduce speed if high density ahead
                    if (road->density > 5.0) {
                        target_speed *= (1.0 - min(road->density / 20.0, 0.7));
                    }
                    
                    vehicle->speed = target_speed;
                    vehicle->position += vehicle->speed * (dt / 3600.0); // Convert to hours
                    vehicle->total_travel_time += dt;
                }
            }
        }
    }
    
    // Remove completed vehicles
    void remove_completed_vehicles() {
        for (auto road : roads) {
            auto it = road->vehicles.begin();
            while (it != road->vehicles.end()) {
                if ((*it)->position >= road->length && 
                    signals[road->to_intersection]->is_green &&
                    road->id == (*it)->destination_road) {
                    
                    #pragma omp critical
                    {
                        total_travel_time += (*it)->total_travel_time;
                        total_wait_time += (*it)->total_wait_time;
                        completed_vehicles++;
                    }
                    
                    it = road->vehicles.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }
    
    // PARALLEL STATISTICS CALCULATION
    void calculate_statistics(double& avg_travel, double& avg_wait, 
                             double& avg_queue, double& throughput) {
        
        // Parallel reduction for queue lengths
        double total_queue = 0.0;
        
        #pragma omp parallel for reduction(+:total_queue)
        for (size_t i = 0; i < roads.size(); i++) {
            total_queue += roads[i]->vehicles.size();
        }
        
        avg_travel = (completed_vehicles > 0) ? 
                     total_travel_time / completed_vehicles : 0.0;
        avg_wait = (completed_vehicles > 0) ? 
                   total_wait_time / completed_vehicles : 0.0;
        avg_queue = total_queue / roads.size();
        throughput = completed_vehicles / (simulation_time / 3600.0); // vehicles per hour
    }
    
    // Main simulation loop
    void run_simulation(double duration_seconds, double dt, bool parallel = true) {
        int old_num_threads = omp_get_max_threads();
        
        if (!parallel) {
            omp_set_num_threads(1);
        }
        
        double time = 0.0;
        int step = 0;
        
        while (time < duration_seconds) {
            // Generate vehicles based on time slot
            if (step % 10 == 0) {
                int num_to_generate = get_vehicle_arrival_rate() / 10;
                generate_vehicles(num_to_generate);
            }
            
            // Update densities
            update_road_densities();
            
            // Optimize signals
            optimize_signals(dt);
            
            // Simulate vehicle movement
            simulate_vehicles(dt);
            
            // Remove completed vehicles
            remove_completed_vehicles();
            
            time += dt;
            simulation_time = time;
            step++;
        }
        
        if (!parallel) {
            omp_set_num_threads(old_num_threads);
        }
    }
    
    void print_statistics(const string& label) {
        double avg_travel, avg_wait, avg_queue, throughput;
        calculate_statistics(avg_travel, avg_wait, avg_queue, throughput);
        
        cout << "\n========== " << label << " ==========\n";
        cout << fixed << setprecision(2);
        cout << "Completed Vehicles: " << completed_vehicles << "\n";
        cout << "Average Travel Time: " << avg_travel << " seconds\n";
        cout << "Average Wait Time: " << avg_wait << " seconds\n";
        cout << "Average Queue Length: " << avg_queue << " vehicles\n";
        cout << "Throughput: " << throughput << " vehicles/hour\n";
        
        // Print road densities
        cout << "\nRoad Densities (vehicles/km):\n";
        for (auto road : roads) {
            cout << "  Road " << road->id << ": " << road->density 
                 << " (Speed: " << road->current_speed_limit << " km/h)\n";
        }
    }
    
    void reset() {
        for (auto v : all_vehicles) delete v;
        all_vehicles.clear();
        for (auto r : roads) r->vehicles.clear();
        
        vehicle_id_counter = 0;
        total_travel_time = 0.0;
        total_wait_time = 0.0;
        completed_vehicles = 0;
        simulation_time = 0.0;
    }
};

// Performance comparison function
void compare_performance(int num_threads_array[], int num_configs) {
    cout << "\n╔════════════════════════════════════════════════════════════╗\n";
    cout << "║         PARALLEL PERFORMANCE COMPARISON TABLE             ║\n";
    cout << "╚════════════════════════════════════════════════════════════╝\n\n";
    
    double sequential_time = 0.0;
    vector<double> parallel_times(num_configs);
    
    cout << setw(10) << "Threads" << " | " 
         << setw(15) << "Time (sec)" << " | "
         << setw(12) << "Speedup" << " | "
         << setw(12) << "Efficiency" << "\n";
    cout << string(65, '-') << "\n";
    
    for (int config = 0; config < num_configs; config++) {
        int num_threads = num_threads_array[config];
        omp_set_num_threads(num_threads);
        
        TrafficNetwork network(4);
        network.set_time_slot(MORNING_RUSH);
        
        double start_time = omp_get_wtime();
        network.run_simulation(300.0, 1.0, true); // 5 minutes simulation
        double end_time = omp_get_wtime();
        
        double elapsed = end_time - start_time;
        parallel_times[config] = elapsed;
        
        if (num_threads == 1) {
            sequential_time = elapsed;
        }
        
        double speedup = (sequential_time > 0) ? sequential_time / elapsed : 1.0;
        double efficiency = speedup / num_threads;
        
        cout << fixed << setprecision(4);
        cout << setw(10) << num_threads << " | "
             << setw(15) << elapsed << " | "
             << setw(12) << speedup << " | "
             << setw(12) << (efficiency * 100.0) << "%\n";
    }
}

int main() {
    cout << "╔═══════════════════════════════════════════════════════════════╗\n";
    cout << "║  PARALLEL TRAFFIC SIMULATION WITH TIME-DEPENDENT OPTIMIZATION ║\n";
    cout << "║              (Basavanagudi Road Network Model)                ║\n";
    cout << "╚═══════════════════════════════════════════════════════════════╝\n";
    
    srand(time(NULL));
    
    // Simulation parameters
    double simulation_duration = 300.0; // 5 minutes
    double dt = 1.0; // 1 second timestep
    
    // Time slot simulations
    TimeSlot time_slots[] = {MORNING_RUSH, AFTERNOON, EVENING_RUSH};
    string time_labels[] = {"MORNING RUSH (8-10 AM)", "AFTERNOON (2-3 PM)", "EVENING RUSH (6-8 PM)"};
    
    cout << "\n\n▶▶▶ SIMULATING DIFFERENT TIME PERIODS ◀◀◀\n";
    
    for (int i = 0; i < 3; i++) {
        TrafficNetwork network(4);
        network.set_time_slot(time_slots[i]);
        
        cout << "\n\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
        cout << "  SIMULATING: " << time_labels[i] << "\n";
        cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
        
        double start_time = omp_get_wtime();
        network.run_simulation(simulation_duration, dt, true);
        double end_time = omp_get_wtime();
        
        network.print_statistics(time_labels[i]);
        cout << "\nSimulation Time: " << (end_time - start_time) << " seconds\n";
    }
    
    // Performance comparison
    cout << "\n\n▶▶▶ SEQUENTIAL VS PARALLEL PERFORMANCE ◀◀◀\n";
    int thread_configs[] = {1, 2, 4, 8};
    compare_performance(thread_configs, 4);
    
    cout << "\n\n╔═══════════════════════════════════════════════════════════════╗\n";
    cout << "║                    SIMULATION COMPLETE                        ║\n";
    cout << "╚═══════════════════════════════════════════════════════════════╝\n\n";
    
    return 0;
}