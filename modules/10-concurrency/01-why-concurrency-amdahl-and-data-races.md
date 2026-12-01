# Why concurrency? Amdahl's law & data races

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · [Thread lifecycle: jthread & cancellation](02-thread-lifecycle-jthread-and-cancellation.md) →

## Two different reasons to use threads

| Goal | What you're buying | Example |
|------|--------------------|---------|
| **Scalability** (performance) | Throughput: split *independent* computation across cores | Hash 10 GB of flow records on 32 cores; per-core RX queues (RSS) |
| **Separation of concerns** (structure) | Responsiveness: give each long-running duty its own thread so it can't block the others | A UI thread, a background spell-checker, a disk/network I/O thread; a routing daemon's BGP keepalive thread that must not stall behind an SPF run |

The two goals pull in different directions. Separation of concerns is about **latency** and design
clarity, and is worth having even on one core. Scalability is about **throughput**, and it's limited
by the serial parts of the program.

## Amdahl's law

If a fraction `p` of the work can run in parallel and `1 − p` must run serially, then on `N` cores:

```
speedup(N) = 1 / ((1 − p) + p / N)      and as N → ∞:  speedup → 1 / (1 − p)
```

<!-- snippet: ../../exercises/10-concurrency/amdahl.cpp -->
*Source: [`exercises/10-concurrency/amdahl.cpp`](../../exercises/10-concurrency/amdahl.cpp). Built and run by CI.*

```cpp
// Amdahl's law: speedup(N) = 1 / ((1 - p) + p / N), p = parallel fraction.
#include <cstdio>

constexpr double speedup(double p, int n) { return 1.0 / ((1.0 - p) + p / n); }

int main() {
    const double fractions[] = {0.50, 0.90, 0.95, 0.99};
    const int cores[] = {1, 2, 4, 8, 16, 64, 1024};
    std::printf("%-8s", "p \\ N");
    for (int n : cores) std::printf("%8d", n);
    std::printf("%10s\n", "limit");
    for (double p : fractions) {
        std::printf("%-8.2f", p);
        for (int n : cores) std::printf("%8.2f", speedup(p, n));
        std::printf("%10.1f\n", 1.0 / (1.0 - p));   // N -> infinity
    }
    static_assert(speedup(0.95, 1) == 1.0);
}
```
<!-- /snippet -->

Output (rounded):

```
p \ N          1       2       4       8      16      64    1024     limit
0.90        1.00    1.82    3.08    4.71    6.40    8.77    9.91      10.0
0.95        1.00    1.90    3.48    5.93    9.14   15.42   19.64      20.0
0.99        1.00    1.98    3.88    7.48   13.91   39.26   91.18     100.0
```

A program that is **95 % parallel can never go faster than 20×**, however many cores you add.
"Serial" includes more than obviously sequential code:

- time spent **waiting for a contended lock** (the critical section runs one thread at a time),
- **joining and restarting** threads between successive algorithms (fork/join overhead per phase),
- cache-line ping-pong on shared counters (**false sharing** and true sharing),
- a single-threaded allocator or a global logger mutex.

> **Kernel lens:** this is why the kernel went from the Big Kernel Lock to fine-grained locks,
> then to per-CPU data, RCU, and lockless fast paths. Each step shrank `1 − p`. The same thinking
> drives a NIC with one RX/TX queue pair per core.
> *Gustafson's law* is the optimistic counterpart: if the **problem size grows** with N, the
> parallel part dominates and scaling looks better. Know both.

## Data races are undefined behaviour

A **data race** happens when two threads access the same memory location, **at least one access
is a write**, **at least one access is non-atomic**, and nothing orders the two accesses
(no *happens-before* relation from a mutex, an atomic, a join, …).
A program with a data race has **undefined behaviour**. That doesn't mean "you might lose an
increment". The optimizer may assume no races exist and transform your code in surprising ways
(hoist a load out of a loop, tear a 64-bit write, merge stores).

```cpp
bool done = false;                 // NOT atomic
void worker() { while (!done) {} } // compiler may legally turn this into: if (!done) for(;;);
void stop()   { done = true; }     // data race -> UB
```

Fixes, from most to least preferred: **don't share** (message passing, see
[note 08](08-message-passing-and-state-isolation.md)), **share immutable data**, **protect with a mutex**,
use **atomics**. In this example `std::atomic<bool> done` (or a `std::stop_token`) fixes it.

> **Kernel lens:** `volatile` is *not* a synchronization tool in C++ (nor in the kernel,
> see `Documentation/process/volatile-considered-harmful.rst`). `READ_ONCE()/WRITE_ONCE()` stop
> load/store tearing and fusion but give no ordering. The C++ equivalent is
> `std::atomic<T>` with `memory_order_relaxed`.

## Self-check

<details><summary>1. Your service is 2 % serial. What is the best speedup on 64 cores? On infinite cores?</summary>

`1 / (0.02 + 0.98/64) ≈ 28.3×` on 64 cores; `1 / 0.02 = 50×` on infinite cores.
</details>

<details><summary>2. Two threads do <code>counter++</code> on a plain <code>int</code> and the final value is sometimes right. Is the program correct?</summary>

No. It's a data race, so the behaviour is undefined even when the output looks right. Use `std::atomic<int>` with `fetch_add`, or a mutex.
</details>

<details><summary>3. Name two "hidden" serial fractions in a fork/join pipeline.</summary>

Joining and re-spawning threads between stages, a barrier waiting for the slowest worker (load imbalance), a shared result vector under one lock, and a global allocator lock.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · [Thread lifecycle: jthread & cancellation](02-thread-lifecycle-jthread-and-cancellation.md) →
