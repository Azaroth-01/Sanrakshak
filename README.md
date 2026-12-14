# 🚆 Sanrakshan | Real-Time Railway Interlocking & Centralized Traffic Control

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=c%2B%2B)
![CMake](https://img.shields.io/badge/Build-CMake-064F8C?style=flat-square&logo=cmake)
![JavaScript](https://img.shields.io/badge/Frontend-Vanilla%20JS-F7DF1E?style=flat-square&logo=javascript&logoColor=black)
![WebSockets](https://img.shields.io/badge/Telemetry-WebSockets%20(5%20Hz)-4CAF50?style=flat-square)

**Sanrakshan** *(Sanskrit: Protection)* is a multithreaded railway interlocking simulation inspired by **Centralized Traffic Control (CTC)** systems. Built using C++17 and JavaScript, it models train movement, track resource coordination, priority-based scheduling, dynamic route recovery, and real-time railway monitoring.

The project focuses on applying systems programming, concurrency control, graph algorithms, and real-time communication to railway traffic simulation.

---

## 🏗️ System Architecture

Sanrakshan uses a decoupled backend simulation engine and frontend monitoring dashboard.

### 🔹 Backend — C++17
* Multithreaded simulation engine built using `std::thread`.
* Each train operates through an independent worker thread.
* Manages train scheduling, movement, track acquisition, and simulation state.
* Uses `std::atomic` variables for thread-safe counters and control flags.

### 🔹 Railway Network & Interlocking Layer
* Models stations as graph vertices and track segments as edges.
* Uses `std::mutex`-based synchronization to manage shared track resources.
* Enforces exclusive track occupancy.
* Implements priority-aware yielding when trains contend for resources.

### 🔹 Communication Layer
* WebSocket-based, bidirectional communication between backend and frontend.
* Broadcasts JSON simulation updates approximately every `200 ms` (`5 Hz`).
* Transmits train positions, movement states, track occupancy, and simulation status.

### 🔹 Frontend — JavaScript, HTML & CSS
* Interactive SCADA-inspired railway monitoring dashboard.
* Visualizes train movement, track occupancy, and operational states.
* Synchronizes browser-side train animations with backend simulation updates.
* Displays operational and safety-related alerts.

---

## 🛡️ Key Features

### 1. 🚦 Priority-Aware Interlocking & Collision Avoidance
Implements a railway interlocking simulation that coordinates train access to shared track segments.

**Synchronization strategy:**
* Each track segment has its own mutex.
* Uses non-blocking `try_lock()` to attempt track acquisition.
* Trains yield and retry when a track is unavailable.
* Priority checks allow lower-priority trains to yield to higher-priority trains.
* Tracks simultaneous occupancy and yard-yield/retry events.

> This approach enables independent trains to operate concurrently while enforcing exclusive access to individual track segments.

### 2. 🧭 Dynamic Route Recalculation — Dijkstra's Algorithm
Supports dynamic rerouting when a train encounters an unusable track.

**How it works:**
1. The train checks whether its next track segment is marked as broken.
2. If the track is unusable, the simulation requests a new shortest path.
3. The pathfinding routine calculates a route from the train's current location to its original destination using **Dijkstra's shortest-path algorithm**.
4. The train replaces its previous route and continues along the recalculated path.

### 3. ⚠️ Temporary Speed Restrictions (TSR) & Emergency Stop
* Supports **Temporary Speed Restrictions (TSR)** for controlled train movement in designated sections.
* Provides a global **Emergency Stop** mechanism to halt simulation movement immediately.
* Supports pausing and resuming simulation execution.
* Includes simulation reset functionality that signals active workers to abort and joins all worker threads cleanly before clearing simulation state.

### 4. 📡 Live SCADA Telemetry
An interactive monitoring dashboard provides real-time visibility into the simulation:
* Train identifiers and types
* Current train locations
* Movement states (`MOVING`, `YARD`, etc.)
* Occupied track segments and yard locations
* Simulation status and simulation clock
* Operational alerts and live train movement visualization

---

## 📊 Performance & Stress Testing

The simulation was tested with a **40-train workload** to evaluate concurrent execution, journey completion, and track contention.

### Recorded 40-Train Stress Test

| Metric | Result |
| :--- | :--- |
| **Total trains spawned** | `40` |
| **Journeys completed** | `40 / 40` |
| **Completion rate** | `100%` |
| **Peak active train workers** | `40` |
| **Peak simultaneous track occupancies** | `8` |
| **Yard-yield / retry events** | `19,029` |
| **Approximate test duration** | `7–8 minutes` |

* **Test configuration:** 40 Local trains, 9-stop routes, concurrent train worker execution.
* **Instrumentation:** Atomic counters track spawned trains, completed journeys, active workers, peak worker concurrency, simultaneous track occupancy, and yard-yield/retry events.

> *Note: Benchmark figures represent a recorded test run, not a guaranteed maximum system capacity or a formal reliability certification.*

---

## 🛠️ Tech Stack

| Layer | Technologies |
| :--- | :--- |
| **Backend** | C++17, Crow |
| **Concurrency** | `std::thread`, `std::mutex`, `std::atomic` |
| **Frontend** | Vanilla JavaScript (ES6+), HTML5, CSS3 |
| **Networking** | WebSockets, JSON |
| **Algorithms** | Dijkstra's Shortest Path |
| **Build System** | CMake |

---

## 🚀 Quick Start

### 📦 Prerequisites
* C++17-compatible compiler (`g++`)
* `CMake`
* `Make`
* `Python 3` (for serving the frontend locally)

### ⚙️ Backend Compilation & Execution
```bash
cd backend
mkdir -p build && cd build
cmake ..
cmake --build . -j$(nproc)
./sanrakshan_server
