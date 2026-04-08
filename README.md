# Vortex-RT: M:N User-Space Threading Framework

Vortex-RT is a high-performance, ultra-low-latency M:N user-space threading framework. It completely bypasses OS Ring 0 kernel traps and TLB flushes by manually saving and restoring x86_64 CPU registers via `ucontext`, allowing for millions of context switches per second. 

Built initially in C and optimized with modern C++20 atomics, Vortex-RT bridges the gap between hardware execution and software scheduling.

## 🚀 Core Architecture

* **M:N Threading Model:** Maps `M` lightweight user-space threads to `N` physical OS Pthreads (cores).
* **Distributed Work-Stealing Scheduler:** Eliminates global lock contention. Each physical core has its own lock-free local queue. If a core runs out of work, it dynamically steals threads from other cores using O(1) array traversals.
* **Hardware Spinlocks (Yielding):** Implements `std::atomic_flag` (Compare-And-Swap) hardware instructions. To prevent core starvation, the spinlocks utilize an exponential backoff algorithm that yields cooperatively if the hardware lock cannot be instantly acquired.
* **Asymmetric Deadlock Avoidance:** Structurally guarantees 0% circular-wait conditions when handling highly-contended resources (proven via the Dining Philosophers telemetry).

---

## 📊 Performance Benchmarks

Vortex-RT was designed to completely obliterate standard Linux 1:1 Kernel threads in highly concurrent domains. By avoiding system calls and Futex wait-queues, Vortex achieves massive latency reductions.

```text
========================================================
 [VORTEX-RT] ELITE M:N SCHEDULER TELEMETRY 
========================================================

[TEST 1] Massive Thread Spawning (10000 threads)
[TEST 2] Cooperative Context Switching (1000 threads, 50 yields)
[TEST 3] Lock Contention (200 threads, 2000 locks each)

================ PERFORMANCE RESULTS ================

1. Spawning Latency (Lower is better)
   Kernel (1:1): 1.30011 sec
   Vortex (M:N): 0.08252 sec  <-- Bypassed Ring 0 Traps!

2. Context-Switch Latency (Lower is better)
   Kernel (1:1): 0.17233 sec
   Vortex (M:N): 0.01876 sec  <-- Zero TLB Flushes!

3. High-Contention Locking (Lower is better)
   Kernel Mutex : 0.12075 sec
   Vortex Spin  : 0.08334 sec  <-- 100% Hardware Atomics!
```

---

## ⚙️ Live Telemetry & Work-Stealing

Vortex-RT includes a live UI dashboard that tracks Work-Stealing in real-time. As physical cores consume their local queues, they dynamically steal threads from backlogged cores, maintaining a perfectly distributed workload.

```text
========================================================
 [VORTEX-RT] REAL-TIME M:N WORK-STEALING TELEMETRY
========================================================

[Core 0] Local Queue Size: 00 | [                         ]
[Core 1] Local Queue Size: 00 | [                         ]
[Core 2] Local Queue Size: 00 | [                         ]
[Core 3] Local Queue Size: 00 | [                         ]

Total Threads Completed: 194 / 200
--------------------------------------------------------
LIVE TELEMETRY EVENTS:
[EXIT] Thread 175 finished execution
[EXIT] Thread 179 finished execution
[EXIT] Thread 183 finished execution
[STEAL] Thread 191 stolen by Core 0 (from Core 3)
[EXIT] Thread 191 finished execution
[STEAL] Thread 195 stolen by Core 1 (from Core 3)
[EXIT] Thread 195 finished execution
[EXIT] Thread 199 finished execution
--------------------------------------------------------
```

---

## 🛠️ Build & Run

Ensure you are running on a POSIX-compliant system (Linux/WSL) as Vortex-RT manipulates raw `ucontext` memory.

```bash
# Compile the framework and simulators
make clean && make

# Run the Latency Benchmark
./benchmark

# Run the Work-Stealing Telemetry UI
./demo

# Run the Deadlock Avoidance Simulator
./dining
```
