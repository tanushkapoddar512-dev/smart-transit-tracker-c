# smart-transit-tracker-c
Smart transit tracker and disruption predictor in c with anti spoof checks and file persistence.
# Smart Transit Tracker & Disruption Predictor (C)

A lightweight, hardware-free transit tracking, route query, and disruption-awareness engine written in **C** (`smart_transit_v4.c`). Designed around unorganized private bus corridors—such as Kolkata's **201** and **32A** routes—it models how a commuter decision engine can work without expensive onboard GPS hardware, while addressing real-world reliability concerns.

## Core Architecture (`smart_transit_v4.c`)

* **Data Structures:**
  * `Stop`: Stores stop names and cumulative distance in kilometres from the route origin.
  * `Route`: Holds a route code, corridor label, and ordered array of `Stop` entries.
  * `Bus`: Tracks bus ID, assigned route, current stop index, baseline speed, live speed, verified/rejected ping counts, trust score (`10`–`99`), delay flag, and `TrackingStatus` (`STATUS_HISTORICAL_FALLBACK`, `STATUS_UNVERIFIED_PING`, `STATUS_VERIFIED_LIVE`).
* **Corridor Search & "Wait or Switch" Advice (`query_and_decide`):** Matches user origin and destination queries (case-insensitively), calculates segment distance and estimated arrival times (ETAs) in minutes, flags corridor slowdowns or missing live pings, and highlights the fastest active option.
* **Dynamic Route & Stop Expansion (`add_route_or_stop_menu`):** Lets users add new routes or append stops with distances at runtime without modifying or recompiling the source code.

## How It Addresses Real-World Skepticism

1. **Zero-App-Open Hybrid Fallback (`simulate_zero_active_riders` & `effective_speed`):** If no commuters send active pings, buses automatically fall back to `baseline_speed_kmph` (`STATUS_HISTORICAL_FALLBACK`) so route positions and ETAs remain usable rather than going blank.
2. **Anti-Spoofing & Ping Verification (`submit_ping`):** Rejects reports that claim an off-corridor/at-home position, report near-stationary speed (`<= 0.5 km/h`) for an active moving bus, or jump backward along a route. Rejected pings increment `rejected_pings` and reduce `trust_score` without corrupting bus position; a bus reaches `STATUS_VERIFIED_LIVE` only after valid progression and consensus (`verified_pings >= 2`).
3. **Disruption & Bottleneck Visibility:** Flags routes with zero verified rider pings or slow movement (`< 12.0 km/h`) so commuters can spot potential delays or disruptions early.

## File Persistence (`fopen`, `fprintf`, `fscanf`)

* **Save (`save_system_to_files` — Menu Option 5):** Writes routes and stops to `transit_routes.txt` and bus states to `transit_buses.txt`.
* **Load (`load_system_from_files`):** Automatically loads saved state on startup if both text files are present; otherwise seeds default sample corridor data.
* **Reset (Menu Option 7):** Deletes `transit_routes.txt` and `transit_buses.txt` and restores the default seed network.

## How to Compile and Run

### Using `gcc` (Linux, macOS, Git Bash, or MinGW on Windows)

```bash
gcc -Wall -Wextra smart_transit_v4.c -o smart_transit_v4
```

Run the executable:

```bash
./smart_transit_v4
```
*(On Windows Command Prompt, run `smart_transit_v4.exe`.)*

### Using Code::Blocks

1. Create a new empty C file or project and paste `smart_transit_v4.c` into it.
2. Click **Build and run** (`F9`).

## Menu Overview

* `1`: Search Origin -> Destination & Wait/Switch Advice
* `2`: Add Route or Stop
* `3`: Submit Ping (with Anti-Spoof / Stationary Check)
* `4`: Simulate 0 Active Riders (Historical Fallback Mode)
* `5`: Save Routes & Bus States to Files
* `6`: View All Buses
* `7`: Reset Saved Files & Reload Default Seed
* `0`: Exit
