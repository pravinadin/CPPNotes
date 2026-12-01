# 12-Week Roadmap

About 6–8 hours a week. Each week: read the module README and its notes, do the lab **without looking at the
solution first**, then answer the self-check questions from memory. A checkpoint ends each phase: if you can't
do it comfortably, repeat the phase before moving on.

## Phase 1: the foundations that differ from C (weeks 1–3)

| Week | Modules | Lab | Focus |
|------|---------|-----|-------|
| 1 | [00 Toolchain](modules/00-toolchain-and-debugging/README.md), [01 Fundamentals](modules/01-language-fundamentals/README.md) | sanitizer drill, lab01 | set up CMake, sanitizers, gdb, Compiler Explorer |
| 2 | [02 Object model](modules/02-object-model/README.md) | lab02 `Ipv4`/`Prefix` | initialization rules, `explicit`, `const` |
| 3 | [03 Ownership](modules/03-value-semantics-and-ownership/README.md) | lab03 `UniqueFd`, `PacketBuffer` | **the most important week**: RAII, moves, smart pointers |

**Checkpoint 1:** without notes, write a move-only `MappedFile` RAII class (`open` + `mmap` in the constructor,
`munmap` + `close` in the destructor) exposing a `std::span<const std::byte>`. It must pass ASan, including on an early-return error path.

## Phase 2: abstraction and the type system (weeks 4–6)

| Week | Modules | Lab | Focus |
|------|---------|-----|-------|
| 4 | [04 Polymorphism](modules/04-inheritance-and-polymorphism/README.md) | lab04 | vtables vs ops tables; read the generated assembly |
| 5 | [05 Types & layout](modules/05-types-casts-and-memory-layout/README.md) | lab05 IPv4 parser | strict aliasing, `bit_cast`, `variant` |
| 6 | [06 Callables](modules/06-callables-and-lambdas/README.md), [07 Templates](modules/07-templates-and-generic-programming/README.md) | lab06, lab07 | lambdas, concepts |

**Checkpoint 2:** a `PacketParser` that turns raw Ethernet frames into
`std::variant<Arp, Ipv4Udp, Ipv4Tcp, Unknown>`, built from concept-constrained per-layer parsers, with no UB under `-fsanitize=undefined,alignment`.

## Phase 3: the library and robustness (weeks 7–8)

| Week | Modules | Lab | Focus |
|------|---------|-----|-------|
| 7 | [08 STL](modules/08-stl/README.md) | lab08 LPM table | `vector` mastery, invalidation, algorithms, ranges |
| 8 | [09 Errors & constexpr](modules/09-errors-and-compile-time/README.md) | lab09 | choosing an error strategy; compile-time tests |

**Checkpoint 3:** load 1M routes from a file into the LPM table, report bad lines with `std::expected`, and benchmark
lookups (`std::chrono::steady_clock`) against a sorted-vector design. Explain the difference in terms of cache misses (`perf stat -e cache-misses`).

## Phase 4: concurrency (weeks 9–10)

| Week | Notes | Lab | Focus |
|------|-------|-----|-------|
| 9 | [10 Concurrency](modules/10-concurrency/README.md) notes 1–5 | amdahl, jthread, locks, condvar, latch/barrier/semaphore | lifetime, cancellation, blocking primitives |
| 10 | notes 6–8 | futures, atomics, message_passing | tasks, memory ordering, actors |

**Checkpoint 4:** a fixed-size thread pool (`jthread` + bounded queue + `packaged_task`) with `submit() -> future`,
graceful `stop_token` shutdown, and a `counting_semaphore` cap on in-flight work. It must run clean under TSan at 1, 2 and 64 threads.

## Phase 5: design and capstone (weeks 11–12)

| Week | Modules | Lab |
|------|---------|-----|
| 11 | [11 Design & API](modules/11-design-and-api/README.md) + the patterns guide | lab11 pImpl'd library |
| 12 | Capstone (below) | |

## Capstone projects

Pick one. Each one touches every module.

1. **Mini routing daemon (networking).** A `RibActor` (Module 10) fed by N "peer" threads reading route updates from
   UNIX sockets (`UniqueFd`, `epoll`). LPM lookups (Module 08), `std::expected` parsing (Module 09), and routes installed
   into a network namespace over **rtnetlink** (`RTM_NEWROUTE`). Stretch: a pImpl'd `librib` with a stable ABI.
2. **Collective-communication simulator (AI/ML networks).** Simulate **ring all-reduce** over N worker threads, each with
   a gradient buffer: `std::barrier` per step, SPSC rings as "links" between neighbours (Module 10, note 7), and
   `std::span` chunking (Module 08). Measure how the step count (`2·(N−1)`) and per-link bandwidth match the theoretical
   cost `2·(N−1)/N · size / bw`, then compare against a naive "reduce to rank 0, then broadcast" version.
3. **Lock-free telemetry pipeline (systems).** Per-core SPSC rings of counters, an aggregator thread, a
   `std::atomic<std::shared_ptr<const Snapshot>>` for readers (the RCU idea), and a `std::stop_source` for shutdown.
   Prove it with TSan and a stress test, then measure false sharing with and without `alignas(64)`.
4. **epoll TCP echo/proxy server.** RAII for sockets, `std::span`-based buffers, a callback timer wheel (Module 06)
   for idle timeouts, a thread-per-core accept model with `SO_REUSEPORT`, and graceful shutdown.

## After the curriculum

- Interview prep: work through the [Senior Interview & Design Companion](reference/senior-cpp-interview-design-companion.md), especially Part VII, the question bank.
- *Effective Modern C++* (Meyers); *C++ Concurrency in Action*, 2nd ed. (Williams); *C++ Templates: The Complete Guide*, 2nd ed.
- The [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines), and enable the matching `clang-tidy` checks.
- *Is Parallel Programming Hard, And, If So, What Can You Do About It?* (McKenney), the bridge between kernel and C++ memory models.
- `tools/memory-model/` in the kernel tree and [cppreference: std::memory_order](https://en.cppreference.com/w/cpp/atomic/memory_order).
