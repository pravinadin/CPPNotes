// std::atomic: lock-freedom checks, memory ordering, CAS loops, an SPSC ring, false sharing.
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <type_traits>

// std::atomic<T> requires T to be trivially copyable. Lock-freedom is not promised:
// check it. A non-lock-free atomic falls back to a hidden lock (libatomic).
struct Pair64 { std::uint32_t a, b; };
struct Big    { std::uint64_t a, b, c; };
static_assert(std::is_trivially_copyable_v<Big>);
static_assert(std::atomic<int>::is_always_lock_free);
static_assert(std::atomic<Pair64>::is_always_lock_free);     // 8 bytes on x86-64/arm64

// Single-producer / single-consumer ring: the classic acquire/release handoff,
// the same pattern as a NIC descriptor ring or the kernel's kfifo.
template <class T, std::size_t N>
class SpscRing {
    static_assert((N & (N - 1)) == 0, "N must be a power of two");
public:
    bool push(const T& v) {
        auto h = head_.load(std::memory_order_relaxed);           // only we write head_
        if (h - tail_.load(std::memory_order_acquire) == N) return false;  // full
        buf_[h & (N - 1)] = v;                                     // 1. write the payload
        head_.store(h + 1, std::memory_order_release);             // 2. then publish it
        return true;
    }
    bool pop(T& out) {
        auto t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire)) return false;      // empty; acquire pairs with release
        out = buf_[t & (N - 1)];                                   // payload is visible
        tail_.store(t + 1, std::memory_order_release);             // hand the slot back
        return true;
    }
private:
    // Keep the producer and consumer indices on separate cache lines (no false sharing).
    // std::hardware_destructive_interference_size exists, but GCC warns that it is
    // ABI-unstable; 64 is right for x86-64 and most arm64 cores.
    alignas(64) std::atomic<std::size_t> head_{0};
    alignas(64) std::atomic<std::size_t> tail_{0};
    T buf_[N];
};

int main() {
    std::printf("[atomic] atomic<Big> (24 bytes) lock free at runtime? %s\n",
                std::atomic<Big>{}.is_lock_free() ? "yes" : "no (uses a lock)");

    // A relaxed counter is enough when you need only the final total, not ordering.
    std::atomic<long> hits{0};
    {
        std::jthread a{[&] { for (int i = 0; i < 100000; ++i) hits.fetch_add(1, std::memory_order_relaxed); }};
        std::jthread b{[&] { for (int i = 0; i < 100000; ++i) hits.fetch_add(1, std::memory_order_relaxed); }};
    }
    assert(hits == 200000);

    // CAS loop: atomic "store max" (there is no fetch_max until C++26).
    std::atomic<int> peak{0};
    auto update_max = [&](int v) {
        int cur = peak.load(std::memory_order_relaxed);
        while (v > cur && !peak.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
    };
    {
        std::jthread a{[&] { for (int i = 0; i < 1000; ++i) update_max(i); }};
        std::jthread b{[&] { for (int i = 1000; i > 0; --i) update_max(i * 2); }};
    }
    assert(peak == 2000);

    SpscRing<std::uint64_t, 1024> ring;
    constexpr std::uint64_t kN = 1'000'000;
    std::uint64_t sum = 0;
    {
        std::jthread prod{[&] { for (std::uint64_t i = 1; i <= kN; ++i) while (!ring.push(i)) {} }};
        std::jthread cons{[&] {
            std::uint64_t v;
            for (std::uint64_t got = 0; got < kN;) if (ring.pop(v)) { sum += v; ++got; }
        }};
    }
    assert(sum == kN * (kN + 1) / 2);
    std::printf("[spsc] transferred %llu items, checksum ok\n", (unsigned long long)kN);
}
