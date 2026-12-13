#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ROUTES 20
#define MAX_STOPS_PER_ROUTE 40
#define MAX_BUSES 50
#define NAME_LEN 60

#define ROUTES_FILE "transit_routes.txt"
#define BUSES_FILE  "transit_buses.txt"

typedef enum {
    STATUS_HISTORICAL_FALLBACK = 0,
    STATUS_UNVERIFIED_PING = 1,
    STATUS_VERIFIED_LIVE = 2
} TrackingStatus;

typedef struct {
    char name[NAME_LEN];
    float distance_from_start_km;
} Stop;

typedef struct {
    char route_code[16];
    char corridor_label[NAME_LEN];
    Stop stops[MAX_STOPS_PER_ROUTE];
    int stop_count;
} Route;

typedef struct {
    int bus_id;
    char route_code[16];
    int current_stop_idx;
    float baseline_speed_kmph;
    float current_speed_kmph;
    int verified_pings;
    int rejected_pings;
    int trust_score;
    int is_delayed;
    TrackingStatus status;
} Bus;

static void trim_line(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r' || str[len - 1] == ' ')) {
        str[len - 1] = '\0';
        len--;
    }
    size_t start = 0;
    while (str[start] == ' ') {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, strlen(str + start) + 1);
    }
}

static int contains_ci(const char *haystack, const char *needle) {
    if (!needle[0]) return 1;
    size_t h_len = strlen(haystack);
    size_t n_len = strlen(needle);
    if (n_len > h_len) return 0;

    for (size_t i = 0; i <= h_len - n_len; i++) {
        size_t j = 0;
        while (j < n_len) {
            char a = (char)tolower((unsigned char)haystack[i + j]);
            char b = (char)tolower((unsigned char)needle[j]);
            if (a != b) break;
            j++;
        }
        if (j == n_len) return 1;
    }
    return 0;
}

static void read_line(const char *prompt, char *buffer, size_t size) {
    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) != NULL) {
        trim_line(buffer);
    } else if (size > 0) {
        buffer[0] = '\0';
    }
}

static const char *status_label(TrackingStatus st) {
    switch (st) {
        case STATUS_VERIFIED_LIVE: return "VERIFIED_LIVE";
        case STATUS_UNVERIFIED_PING: return "UNVERIFIED_PING";
        default: return "HISTORICAL_FALLBACK";
    }
}

static int find_route_index(const Route routes[], int route_count, const char *route_code) {
    for (int i = 0; i < route_count; i++) {
        if (contains_ci(routes[i].route_code, route_code)) {
            return i;
        }
    }
    return -1;
}

static int find_stop_in_route(const Route *route, const char *query) {
    for (int i = 0; i < route->stop_count; i++) {
        if (contains_ci(route->stops[i].name, query)) {
            return i;
        }
    }
    return -1;
}

static int add_stop_to_route(Route *route, const char *stop_name, float dist_km) {
    if (route->stop_count >= MAX_STOPS_PER_ROUTE) {
        return 0;
    }
    strncpy(route->stops[route->stop_count].name, stop_name, NAME_LEN - 1);
    route->stops[route->stop_count].name[NAME_LEN - 1] = '\0';
    route->stops[route->stop_count].distance_from_start_km = dist_km;
    route->stop_count++;
    return 1;
}

static void seed_network(Route routes[], int *route_count, Bus buses[], int *bus_count) {
    *route_count = 2;

    strcpy(routes[0].route_code, "201");
    strcpy(routes[0].corridor_label, "Dunlop - Shyambazar - Esplanade - Sector V");
    routes[0].stop_count = 0;
    add_stop_to_route(&routes[0], "Dunlop", 0.0f);
    add_stop_to_route(&routes[0], "Baranagar", 2.2f);
    add_stop_to_route(&routes[0], "Shyambazar", 8.5f);
    add_stop_to_route(&routes[0], "Esplanade", 14.2f);
    add_stop_to_route(&routes[0], "Ultadanga", 18.0f);
    add_stop_to_route(&routes[0], "Karunamoyee", 22.1f);
    add_stop_to_route(&routes[0], "Sector V", 25.4f);

    strcpy(routes[1].route_code, "32A");
    strcpy(routes[1].corridor_label, "Dunlop - Belghoria - Ultadanga - Sector V");
    routes[1].stop_count = 0;
    add_stop_to_route(&routes[1], "Dunlop", 0.0f);
    add_stop_to_route(&routes[1], "Belghoria", 3.1f);
    add_stop_to_route(&routes[1], "Baranagar", 5.8f);
    add_stop_to_route(&routes[1], "Ultadanga", 12.6f);
    add_stop_to_route(&routes[1], "Karunamoyee", 16.9f);
    add_stop_to_route(&routes[1], "Sector V", 20.1f);

    *bus_count = 3;
    buses[0] = (Bus){101, "201", 1, 18.0f, 11.0f, 1, 0, 55, 1, STATUS_UNVERIFIED_PING};
    buses[1] = (Bus){102, "32A", 2, 21.0f, 22.0f, 2, 0, 85, 0, STATUS_VERIFIED_LIVE};
    buses[2] = (Bus){103, "201", 3, 19.0f, 19.0f, 2, 0, 80, 0, STATUS_VERIFIED_LIVE};
}

/* Saves routes, stops, and bus states using fopen + fprintf */
static int save_system_to_files(const Route routes[], int route_count,
                                const Bus buses[], int bus_count) {
    FILE *rfp = fopen(ROUTES_FILE, "w");
    if (!rfp) {
        printf("Error: Could not open %s for writing.\n", ROUTES_FILE);
        return 0;
    }

    fprintf(rfp, "%d\n", route_count);
    for (int r = 0; r < route_count; r++) {
        fprintf(rfp, "%s|%s|%d\n",
                routes[r].route_code,
                routes[r].corridor_label,
                routes[r].stop_count);
        for (int s = 0; s < routes[r].stop_count; s++) {
            fprintf(rfp, "%s|%.3f\n",
                    routes[r].stops[s].name,
                    routes[r].stops[s].distance_from_start_km);
        }
    }
    fclose(rfp);

    FILE *bfp = fopen(BUSES_FILE, "w");
    if (!bfp) {
        printf("Error: Could not open %s for writing.\n", BUSES_FILE);
        return 0;
    }

    fprintf(bfp, "%d\n", bus_count);
    for (int b = 0; b < bus_count; b++) {
        fprintf(bfp, "%d|%s|%d|%.2f|%.2f|%d|%d|%d|%d|%d\n",
                buses[b].bus_id,
                buses[b].route_code,
                buses[b].current_stop_idx,
                buses[b].baseline_speed_kmph,
                buses[b].current_speed_kmph,
                buses[b].verified_pings,
                buses[b].rejected_pings,
                buses[b].trust_score,
                buses[b].is_delayed,
                (int)buses[b].status);
    }
    fclose(bfp);

    printf("Saved %d route(s) to %s and %d bus(es) to %s.\n",
           route_count, ROUTES_FILE, bus_count, BUSES_FILE);
    return 1;
}

/* Loads routes, stops, and bus states using fopen + fscanf */
static int load_system_from_files(Route routes[], int *route_count,
                                 Bus buses[], int *bus_count) {
    FILE *rfp = fopen(ROUTES_FILE, "r");
    FILE *bfp = fopen(BUSES_FILE, "r");
    if (!rfp || !bfp) {
        if (rfp) fclose(rfp);
        if (bfp) fclose(bfp);
        return 0;
    }

    int loaded_routes = 0;
    if (fscanf(rfp, "%d\n", &loaded_routes) != 1 ||
        loaded_routes <= 0 || loaded_routes > MAX_ROUTES) {
        fclose(rfp);
        fclose(bfp);
        return 0;
    }

    for (int r = 0; r < loaded_routes; r++) {
        int s_count = 0;
        if (fscanf(rfp, "%15[^|]|%59[^|]|%d\n",
                   routes[r].route_code,
                   routes[r].corridor_label,
                   &s_count) != 3 ||
            s_count < 0 || s_count > MAX_STOPS_PER_ROUTE) {
            fclose(rfp);
            fclose(bfp);
            return 0;
        }
        routes[r].stop_count = 0;

        for (int s = 0; s < s_count; s++) {
            char stop_name[NAME_LEN];
            float dist_km = 0.0f;
            if (fscanf(rfp, "%59[^|]|%f\n", stop_name, &dist_km) != 2) {
                fclose(rfp);
                fclose(bfp);
                return 0;
            }
            add_stop_to_route(&routes[r], stop_name, dist_km);
        }
    }
    fclose(rfp);

    int loaded_buses = 0;
    if (fscanf(bfp, "%d\n", &loaded_buses) != 1 ||
        loaded_buses < 0 || loaded_buses > MAX_BUSES) {
        fclose(bfp);
        return 0;
    }

    for (int b = 0; b < loaded_buses; b++) {
        int status_int = 0;
        if (fscanf(bfp, "%d|%15[^|]|%d|%f|%f|%d|%d|%d|%d|%d\n",
                   &buses[b].bus_id,
                   buses[b].route_code,
                   &buses[b].current_stop_idx,
                   &buses[b].baseline_speed_kmph,
                   &buses[b].current_speed_kmph,
                   &buses[b].verified_pings,
                   &buses[b].rejected_pings,
                   &buses[b].trust_score,
                   &buses[b].is_delayed,
                   &status_int) != 10) {
            fclose(bfp);
            return 0;
        }
        if (status_int < STATUS_HISTORICAL_FALLBACK || status_int > STATUS_VERIFIED_LIVE) {
            status_int = STATUS_HISTORICAL_FALLBACK;
        }
        buses[b].status = (TrackingStatus)status_int;
    }
    fclose(bfp);

    *route_count = loaded_routes;
    *bus_count = loaded_buses;
    printf("Loaded persisted state: %d route(s) from %s and %d bus(es) from %s.\n",
           *route_count, ROUTES_FILE, *bus_count, BUSES_FILE);
    return 1;
}

static float effective_speed(const Bus *bus) {
    if (bus->status == STATUS_HISTORICAL_FALLBACK || bus->verified_pings == 0) {
        return bus->baseline_speed_kmph;
    }
    return bus->current_speed_kmph;
}

static float compute_eta_minutes(const Route *route, const Bus *bus, int dest_idx) {
    if (bus->current_stop_idx > dest_idx) {
        return -1.0f;
    }
    if (bus->current_stop_idx == dest_idx) {
        return 0.5f;
    }
    float dist_km = route->stops[dest_idx].distance_from_start_km -
                    route->stops[bus->current_stop_idx].distance_from_start_km;
    if (dist_km < 0.0f) dist_km = -dist_km;

    float spd = effective_speed(bus);
    if (spd <= 1.0f) return 999.0f;
    return (dist_km / spd) * 60.0f;
}

static void submit_ping(Route routes[], int route_count, Bus buses[], int bus_count,
                        int bus_id, int reported_stop_idx, float reported_speed_kmph,
                        int off_corridor_flag) {
    int b_idx = -1;
    for (int i = 0; i < bus_count; i++) {
        if (buses[i].bus_id == bus_id) {
            b_idx = i;
            break;
        }
    }
    if (b_idx == -1) {
        printf("Bus #%d not found.\n", bus_id);
        return;
    }

    int r_idx = find_route_index(routes, route_count, buses[b_idx].route_code);
    if (r_idx == -1 || reported_stop_idx < 0 || reported_stop_idx >= routes[r_idx].stop_count) {
        printf("REJECTED: Invalid route or stop index.\n");
        buses[b_idx].rejected_pings++;
        return;
    }

    if (off_corridor_flag) {
        buses[b_idx].rejected_pings++;
        buses[b_idx].trust_score -= 10;
        if (buses[b_idx].trust_score < 10) buses[b_idx].trust_score = 10;
        printf("REJECTED PING on Bus #%d: Off-corridor claim rejected. Position unchanged.\n", bus_id);
        return;
    }

    if (reported_speed_kmph <= 0.5f) {
        buses[b_idx].rejected_pings++;
        buses[b_idx].trust_score -= 5;
        if (buses[b_idx].trust_score < 10) buses[b_idx].trust_score = 10;
        printf("REJECTED PING on Bus #%d: Speed %.1f km/h indicates stationary user, not moving bus.\n",
               bus_id, reported_speed_kmph);
        return;
    }

    if (reported_stop_idx < buses[b_idx].current_stop_idx) {
        buses[b_idx].rejected_pings++;
        printf("REJECTED PING on Bus #%d: Stop %s is behind current stop %s.\n",
               bus_id,
               routes[r_idx].stops[reported_stop_idx].name,
               routes[r_idx].stops[buses[b_idx].current_stop_idx].name);
        return;
    }

    buses[b_idx].current_stop_idx = reported_stop_idx;
    buses[b_idx].current_speed_kmph = reported_speed_kmph;
    buses[b_idx].verified_pings++;
    buses[b_idx].is_delayed = (reported_speed_kmph < 12.0f) ? 1 : 0;

    buses[b_idx].trust_score += 10;
    if (buses[b_idx].trust_score > 99) buses[b_idx].trust_score = 99;

    if (buses[b_idx].verified_pings >= 2) {
        buses[b_idx].status = STATUS_VERIFIED_LIVE;
    } else {
        buses[b_idx].status = STATUS_UNVERIFIED_PING;
    }

    printf("ACCEPTED PING on Bus #%d -> Stop: %s | Speed: %.1f km/h | Status: %s | Trust: %d%%\n",
           bus_id,
           routes[r_idx].stops[reported_stop_idx].name,
           reported_speed_kmph,
           status_label(buses[b_idx].status),
           buses[b_idx].trust_score);
}

static void simulate_zero_active_riders(Bus buses[], int bus_count) {
    for (int i = 0; i < bus_count; i++) {
        buses[i].verified_pings = 0;
        buses[i].current_speed_kmph = buses[i].baseline_speed_kmph;
        buses[i].is_delayed = (buses[i].baseline_speed_kmph < 12.0f) ? 1 : 0;
        buses[i].trust_score = 52;
        buses[i].status = STATUS_HISTORICAL_FALLBACK;
    }
    printf("\n[Zero-Rider Fallback Active]: 0 live pings. Using historical baseline speeds.\n");
}

static void query_and_decide(const Route routes[], int route_count,
                             const Bus buses[], int bus_count,
                             const char *origin_q, const char *dest_q) {
    int found_any = 0;
    float best_eta = 1e9f;
    char best_summary[180] = "";

    printf("\n=== Corridor Query: %s -> %s ===\n", origin_q, dest_q);

    for (int r = 0; r < route_count; r++) {
        int o_idx = find_stop_in_route(&routes[r], origin_q);
        int d_idx = find_stop_in_route(&routes[r], dest_q);

        if (o_idx != -1 && d_idx != -1 && o_idx < d_idx) {
            float seg_km = routes[r].stops[d_idx].distance_from_start_km -
                           routes[r].stops[o_idx].distance_from_start_km;
            printf("\nRoute %s (%s): %s -> %s (%.1f km)\n",
                   routes[r].route_code, routes[r].corridor_label,
                   routes[r].stops[o_idx].name, routes[r].stops[d_idx].name, seg_km);

            int route_pings = 0;
            int slow_buses = 0;
            int has_bus = 0;

            for (int b = 0; b < bus_count; b++) {
                if (strcmp(buses[b].route_code, routes[r].route_code) == 0) {
                    route_pings += buses[b].verified_pings;
                    float spd = effective_speed(&buses[b]);
                    if (spd < 12.0f) slow_buses++;

                    float eta = compute_eta_minutes(&routes[r], &buses[b], d_idx);
                    if (eta >= 0.0f) {
                        found_any = 1;
                        has_bus = 1;
                        printf("  - Bus #%d | Near: %-12s | Speed: %4.1f km/h | ETA: %.1f min | Trust: %d%% [%s]\n",
                               buses[b].bus_id,
                               routes[r].stops[buses[b].current_stop_idx].name,
                               spd,
                               eta,
                               buses[b].trust_score,
                               status_label(buses[b].status));

                        if (eta < best_eta) {
                            best_eta = eta;
                            snprintf(best_summary, sizeof(best_summary),
                                     "Wait/Board Bus #%d on Route %s (~%.1f min to %s)",
                                     buses[b].bus_id, routes[r].route_code,
                                     eta, routes[r].stops[d_idx].name);
                        }
                    }
                }
            }

            if (!has_bus) {
                printf("  - No active buses ahead of %s on Route %s.\n",
                       routes[r].stops[d_idx].name, routes[r].route_code);
            }
            if (route_pings == 0) {
                printf("  - Disruption Notice: 0 verified rider pings on Route %s (using historical baseline).\n",
                       routes[r].route_code);
            } else if (slow_buses > 0) {
                printf("  - Bottleneck Alert: Slow movement (<12 km/h) detected on Route %s.\n",
                       routes[r].route_code);
            }
        }
    }

    if (!found_any) {
        printf("\nNo matching corridor route/bus found for '%s' -> '%s'.\n", origin_q, dest_q);
        printf("Add new stops/routes via Menu Option 2 and save with Option 5.\n");
    } else {
        printf("\n[Wait or Switch Decision]: %s.\n", best_summary);
    }
}

static void add_route_or_stop_menu(Route routes[], int *route_count) {
    char code[16], label[NAME_LEN], stop_name[NAME_LEN], num_buf[32];
    read_line("Route code (e.g., 201, 32A, or new route): ", code, sizeof(code));
    if (!code[0]) return;

    int r_idx = find_route_index(routes, *route_count, code);
    if (r_idx == -1) {
        if (*route_count >= MAX_ROUTES) {
            printf("Max routes reached.\n");
            return;
        }
        r_idx = (*route_count)++;
        strncpy(routes[r_idx].route_code, code, sizeof(routes[r_idx].route_code) - 1);
        routes[r_idx].route_code[sizeof(routes[r_idx].route_code) - 1] = '\0';
        read_line("Corridor label: ", label, sizeof(label));
        strncpy(routes[r_idx].corridor_label, label[0] ? label : "Custom Corridor", NAME_LEN - 1);
        routes[r_idx].corridor_label[NAME_LEN - 1] = '\0';
        routes[r_idx].stop_count = 0;
    }

    read_line("Stop name to add: ", stop_name, sizeof(stop_name));
    read_line("Distance from route start (km): ", num_buf, sizeof(num_buf));
    float dist = strtof(num_buf, NULL);

    if (stop_name[0] && add_stop_to_route(&routes[r_idx], stop_name, dist)) {
        printf("Added '%s' (%.1f km) to Route %s.\n", stop_name, dist, routes[r_idx].route_code);
    }
}

static void ping_menu(Route routes[], int route_count, Bus buses[], int bus_count) {
    char buf[64];
    read_line("Bus ID (101, 102, 103): ", buf, sizeof(buf));
    int bus_id = atoi(buf);

    int b_idx = -1;
    for (int i = 0; i < bus_count; i++) {
        if (buses[i].bus_id == bus_id) {
            b_idx = i;
            break;
        }
    }
    if (b_idx == -1) {
        printf("Bus #%d not found.\n", bus_id);
        return;
    }

    int r_idx = find_route_index(routes, route_count, buses[b_idx].route_code);
    if (r_idx == -1) return;

    for (int s = 0; s < routes[r_idx].stop_count; s++) {
        printf("  [%d] %s (%.1f km)\n", s, routes[r_idx].stops[s].name,
               routes[r_idx].stops[s].distance_from_start_km);
    }

    read_line("Stop index: ", buf, sizeof(buf));
    int stop_idx = atoi(buf);

    read_line("Reported speed km/h (use 0 to test stationary rejection): ", buf, sizeof(buf));
    float spd = strtof(buf, NULL);

    read_line("Off-corridor / fake at-home ping? (1 = Yes, 0 = No): ", buf, sizeof(buf));
    int off_corridor = (atoi(buf) != 0) ? 1 : 0;

    submit_ping(routes, route_count, buses, bus_count, bus_id, stop_idx, spd, off_corridor);
}

static void print_all_buses(const Bus buses[], int bus_count, const Route routes[], int route_count) {
    printf("\n--- Bus Fleet State ---\n");
    for (int i = 0; i < bus_count; i++) {
        int r_idx = find_route_index(routes, route_count, buses[i].route_code);
        const char *stop_name = (r_idx != -1 && buses[i].current_stop_idx < routes[r_idx].stop_count)
                                    ? routes[r_idx].stops[buses[i].current_stop_idx].name
                                    : "Unknown";
        printf("Bus #%d | Route %-4s | Near: %-12s | Speed: %4.1f km/h | VerifiedPings: %d | Rejected: %d | Trust: %d%% | %s\n",
               buses[i].bus_id,
               buses[i].route_code,
               stop_name,
               effective_speed(&buses[i]),
               buses[i].verified_pings,
               buses[i].rejected_pings,
               buses[i].trust_score,
               status_label(buses[i].status));
    }
}

int main(void) {
    Route routes[MAX_ROUTES];
    Bus buses[MAX_BUSES];
    int route_count = 0;
    int bus_count = 0;

    if (!load_system_from_files(routes, &route_count, buses, &bus_count)) {
        printf("No saved state files found. Loading default corridor seed data.\n");
        seed_network(routes, &route_count, buses, &bus_count);
    }

    char buf[64], origin[NAME_LEN], dest[NAME_LEN];

    while (1) {
        printf("\n=== SMART TRANSIT ENGINE v4 (C + File Persistence) ===\n");
        printf("1. Search Origin -> Destination & Wait/Switch Advice\n");
        printf("2. Add Route or Stop\n");
        printf("3. Submit Ping (with Anti-Spoof / Stationary Check)\n");
        printf("4. Simulate 0 Active Riders (Historical Fallback Mode)\n");
        printf("5. Save Routes & Bus States to Files\n");
        printf("6. View All Buses\n");
        printf("7. Reset Saved Files & Reload Default Seed\n");
        printf("0. Exit\n");

        read_line("Select option: ", buf, sizeof(buf));
        int opt = atoi(buf);

        if (opt == 0) {
            break;
        } else if (opt == 1) {
            read_line("Origin: ", origin, sizeof(origin));
            read_line("Destination: ", dest, sizeof(dest));
            query_and_decide(routes, route_count, buses, bus_count, origin, dest);
        } else if (opt == 2) {
            add_route_or_stop_menu(routes, &route_count);
        } else if (opt == 3) {
            ping_menu(routes, route_count, buses, bus_count);
        } else if (opt == 4) {
            simulate_zero_active_riders(buses, bus_count);
        } else if (opt == 5) {
            save_system_to_files(routes, route_count, buses, bus_count);
        } else if (opt == 6) {
            print_all_buses(buses, bus_count, routes, route_count);
        } else if (opt == 7) {
            remove(ROUTES_FILE);
            remove(BUSES_FILE);
            seed_network(routes, &route_count, buses, &bus_count);
            printf("Cleared saved files and restored default seed data.\n");
        } else {
            printf("Invalid option.\n");
        }
    }

    return 0;
}
