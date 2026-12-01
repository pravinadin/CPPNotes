# Atomics & memory ordering

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Futures, promises & tasks](06-futures-promises-and-tasks.md) · [Message passing & state isolation](08-message-passing-and-state-isolation.md) →

`std::atomic<T>` is the **lowest-level** synchronization tool. It's what mutexes, condition variables,
and lock-free queues are built from. Reach for it last, and only for small, well-understood patterns.

## What `std::atomic<T>` accepts

- `T` must be **trivially copyable** (copyable with `memcpy`; no user-defined copy, move, or destructor).
- `compare_exchange_*` compares **object representations** (bytes), not `operator==`.
  Two floats `+0.0`/`-0.0` compare *unequal*, two NaNs with the same bits compare *equal*, and before C++20
  padding bytes could make a CAS fail forever (C++20 made padding bits not take part).
- **Lock-freedom is not guaranteed.** Check `std::atomic<T>::is_always_lock_free` at compile time
  (or `is_lock_free()` at run time). Large types (`> 16` bytes, or 16 bytes without `cmpxchg16b`) fall back to
  a hidden lock in **libatomic**, so link with `-latomic`. A locked atomic in a signal handler can deadlock.

## Memory orders in one table

| Order | Guarantees | Use for |
|-------|-----------|---------|
| `relaxed` | Atomicity only; no ordering with other memory | Statistics counters, IDs, "how many" where only the final total matters |
| `acquire` (loads) / `release` (stores) | Everything written before the **release** store is visible after an **acquire** load that reads that value | **Publishing data**: ring-buffer indices, "init done" flags, the handoff in a mutex |
| `acq_rel` | Both, for a read-modify-write | Reference counts on the decrement-to-zero path, lock-free stacks |
| `seq_cst` (default) | acquire/release **plus** one global order of all seq_cst operations | Default; needed for Dekker/Peterson-style "store mine, then load yours" patterns |

Start with the default `seq_cst`. Weaken an order only with a written argument for why it's safe and a
benchmark showing it matters. On x86 (TSO), acquire and release are free, but seq_cst *stores* cost an
`xchg`/`mfence`. On arm64 the differences are larger (`ldar`/`stlr` vs plain `ldr`/`str` with `dmb`).

<!-- snippet: ../../exercises/10-concurrency/atomics.cpp -->
*Source: [`exercises/10-concurrency/atomics.cpp`](../../exercises/10-concurrency/atomics.cpp). Built and run by CI.*

```cpp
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
```
<!-- /snippet -->

## False sharing

Two atomics updated by different cores but **on the same 64-byte cache line** make the line bounce
between cores (MESI invalidations). That can cost more than a mutex. Separate hot, independently
written variables with `alignas(64)` (or `std::hardware_destructive_interference_size`), as `head_` and `tail_` are above.

> **Kernel lens, the Rosetta stone:**
>
> | Linux kernel | C++ |
> |---|---|
> | `READ_ONCE(x)` / `WRITE_ONCE(x, v)` | `x.load(relaxed)` / `x.store(v, relaxed)` |
> | `smp_load_acquire(&x)` / `smp_store_release(&x, v)` | `x.load(acquire)` / `x.store(v, release)` |
> | `smp_mb()` | `std::atomic_thread_fence(seq_cst)` |
> | `atomic_inc(&v)` (no return value: **unordered**) | `v.fetch_add(1, relaxed)` |
> | `atomic_inc_return(&v)` (value-returning RMW: **fully ordered**) | `v.fetch_add(1)` (seq_cst) |
> | `refcount_dec_and_test()` | `fetch_sub(1, release)`, then an `acquire` fence when it hits 0 (what `shared_ptr` does) |
> | `kfifo` (lockless for a single reader and a single writer) | the `SpscRing` above |
> | `____cacheline_aligned_in_smp` | `alignas(64)` |
>
> The kernel's memory model (LKMM, `tools/memory-model/`) and the C++ model aren't identical
> (the LKMM has address and control dependencies, RCU, and no "out-of-thin-air" values), but the acquire/release reasoning carries over directly.

## Self-check

<details><summary>1. In <code>SpscRing::push</code>, what goes wrong if the <code>head_</code> store is <code>relaxed</code>?</summary>

The consumer can see the new `head_` before the payload write to `buf_` becomes visible, and read a stale or half-written slot. The release store (paired with the consumer's acquire load) is what publishes the payload.
</details>

<details><summary>2. Is <code>std::atomic&lt;std::string&gt;</code> allowed?</summary>

No: `std::string` isn't trivially copyable. Use a mutex, `std::atomic<std::shared_ptr<const std::string>>` (C++20), or an index into immutable storage.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Futures, promises & tasks](06-futures-promises-and-tasks.md) · [Message passing & state isolation](08-message-passing-and-state-isolation.md) →
