# Data Center Server Room Thermal Monitor

A console-based C++ thermal simulation and operations monitor for a 2D server room grid. Built from scratch to practice low-level memory management, pointer arithmetic, and discrete-time physical modeling without external dependencies.

**Authors:** Collaboratively developed with **Fahad Asghar**

---

## Features

- **2D Server Room Simulation:** Models a customizable `rows x cols` grid of server racks (`2x2` up to `15x15`) over discrete 1-hour simulation ticks.
- **Simultaneous Thermal Physics:** Uses a double-buffered temperature matrix so each rack's hourly heat buildup (CPU load + hardware age + radiation from adjacent critical racks - active cooling) is computed simultaneously without skewing neighbors mid-step.
- **Pointer-Driven Core:** Uses dynamic 2D/1D arrays (`new[]` / `delete[]`) with strict pointer arithmetic in the thermal simulation and risk calculation engine.
- **Cooling Unit Logistics:** Recommends the hottest unattended critical rack, dispatches the nearest idle portable cooling unit by Manhattan distance, enforces `< 80.0 C` recall thresholds, and automatically detaches units if a rack burns out.
- **Live Diagnostics & Analytics:** Displays an ASCII thermal heatmap, per-rack diagnostics, a thermal risk matrix, aisle (row) averages, column peaks, and the hottest rack overall.
- **Automated Reporting:** Exports a final operations summary and ASCII grid snapshot to `Thermal_statsreport.txt` upon exit or meltdown.

---

## Thermal Rules & Legend

| Symbol | Status | Temperature Range |
| :---: | :--- | :--- |
| `.` | Normal | `< 65.0 C` |
| `!` | Warning | `65.0 C - 79.9 C` |
| `X` | Critical | `80.0 C - 99.9 C` |
| `+` | Broken (Permanent) | `>= 100.0 C` |
| `U` | Cooling Unit Active | Overrides rack symbol while stationed |

- **Hourly Heat Gain:** `(cpuLoad * 0.15) + (ageMonths * 0.05) + (criticalNeighbors * 4.0)`
- **Active Cooling:** `-25.0 C/hr` per stationed cooling unit (clamped at a `20.0 C` ambient floor)
- **Risk Score:** `temp + (cpuLoad * 0.5)`

---

## Build & Run

Requires any C++11 (or newer) compiler such as `g++`, `clang++`, or MSVC.

```bash
# Compile
g++ -std=c++17 -Wall -Wextra thermal_monitor.cpp -o thermal_monitor

# Run (Linux / macOS)
./thermal_monitor

# Run (Windows)
thermal_monitor.exe
```

---

## Operations Menu

1. **Display Server Room Grid** — View the live ASCII heatmap and status counters.
2. **Inspect Specific Rack** — View temperature, status, CPU load, age, risk score, and stationed unit.
3. **Update CPU Load** — Adjust workload for a single rack or a rectangular block of racks.
4. **Run Thermal Simulation** — Advance the server room hour-by-hour.
5. **Run Thermal Analysis** — View the risk matrix, aisle averages, column peaks, and hottest rack.
6. **Dispatch Cooling Unit** — Send the nearest idle unit to a Warning or Critical rack.
7. **Recall Cooling Unit** — Pull back units once their rack cools below `80.0 C`.
8. **View Cooling Units Status** — Inspect all units, locations, and active states.
9. **Generate Final Report & Exit** — Save `Thermal_statsreport.txt` and cleanly free all memory.