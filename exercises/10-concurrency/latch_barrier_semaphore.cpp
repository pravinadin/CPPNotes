// std::latch, std::barrier (with completion step and arrive_and_drop), and semaphores.
#include <algorithm>
#include <atomic>
#include <barrier>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <latch>
#include <semaphore>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

// latch: single-use countdown. Here it is a "start gate" so all workers begin together,
// removing thread-start skew from a test or benchmark, plus an "all initialised" gate.
void demo_latch() {
    constexpr int N = 4;
    std::latch ready{N};          // workers -> main: "I'm initialised"
    std::latch go{1};             // main -> workers: "start now"
    std::atomic<int> started{0};
    {
        std::vector<std::jthread> ws;
        for (int i = 0; i < N; ++i)
            ws.emplace_back([&] {
                // ... per-thread init (allocate buffers, pin CPU, open sockets) ...
                ready.count_down();
                go.wait();
                started.fetch_add(1);
            });
        ready.wait();             // every worker is initialised
        go.count_down();          // release them all at once
    }
    assert(started == N);
    std::puts("[latch] all workers initialised, then released together");
}

// barrier: reusable, phase-based. The completion function runs exactly once per phase,
// on one of the participating threads, after all have arrived and before any proceeds.
void demo_barrier() {
    constexpr int N = 4, kPhases = 5;
    std::vector<int> cur(N, 1), next(N, 0);
    int phase = 0;
    auto on_phase_done = [&]() noexcept { cur.swap(next); ++phase; };
    std::barrier sync{N, on_phase_done};
    {
        std::vector<std::jthread> ws;
        for (int id = 0; id < N; ++id)
            ws.emplace_back([&, id] {
                for (int p = 0; p < kPhases; ++p) {
                    next[id] = cur[id] + cur[(id + 1) % N];   // read the previous phase only
                    sync.arrive_and_wait();
                }
            });
    }
    assert(phase == kPhases);
    std::printf("[barrier] %d phases, cur[0]=%d (expected 32)\n", phase, cur[0]);
    assert(cur[0] == 32);         // every value doubles each phase: 1 * 2^5

    // arrive_and_drop: a participant leaves for good; later phases expect one fewer.
    std::atomic<int> phases_seen{0};
    std::barrier shrinking{3, [&]() noexcept { phases_seen.fetch_add(1); }};
    {
        std::jthread quitter{[&] { shrinking.arrive_and_drop(); }};   // in phase 0, then gone
        std::jthread a{[&] { for (int i = 0; i < 3; ++i) shrinking.arrive_and_wait(); }};
        std::jthread b{[&] { for (int i = 0; i < 3; ++i) shrinking.arrive_and_wait(); }};
    }
    assert(phases_seen == 3);
    std::puts("[barrier] arrive_and_drop: later phases completed with 2 participants");
}

// counting_semaphore: cap concurrency at K "slots" (connections, DMA descriptors, ...).
void demo_counting_semaphore() {
    constexpr int K = 3;
    std::counting_semaphore<K> slots{K};
    std::atomic<int> in_use{0}, peak{0};
    {
        std::vector<std::jthread> clients;
        for (int i = 0; i < 12; ++i)
            clients.emplace_back([&] {
                slots.acquire();
                int now = in_use.fetch_add(1) + 1;
                int p = peak.load();
                while (now > p && !peak.compare_exchange_weak(p, now)) {}
                std::this_thread::sleep_for(2ms);          // "use the connection"
                in_use.fetch_sub(1);
                slots.release();
            });
    }
    assert(peak <= K);
    std::printf("[counting_semaphore] 12 clients, peak concurrency %d (limit %d)\n", peak.load(), K);
}

// binary_semaphore: a signal. Unlike a mutex, the thread that releases it need not be
// the thread that acquired it, which is exactly what ping-pong needs.
void demo_binary_semaphore() {
    std::binary_semaphore ping{0}, pong{0};
    int rally = 0;
    {
        std::jthread a{[&] { for (int i = 0; i < 5; ++i) { ++rally; ping.release(); pong.acquire(); } }};
        std::jthread b{[&] { for (int i = 0; i < 5; ++i) { ping.acquire(); ++rally; pong.release(); } }};
    }
    assert(rally == 10);
    std::puts("[binary_semaphore] 10 strictly alternating hits");
}

int main() {
    demo_latch();
    demo_barrier();
    demo_counting_semaphore();
    demo_binary_semaphore();
}
