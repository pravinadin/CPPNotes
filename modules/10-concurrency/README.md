# Module 10 · Concurrency & the Memory Model

> **Trainer's framing:** kernel engineers arrive with strong intuition (spinlocks, RCU, `smp_*` barriers,
> lockdep). This module maps that intuition onto the standard C++ toolkit, from the highest-level tool
> (**don't share**) down to the lowest (`std::atomic` with explicit memory orders). Work through it **top-down**
> and use the lowest tool only when a profiler asks for it.

## Learning objectives

- [ ] Tell **scalability** (throughput) from **separation of concerns** (responsiveness), and bound speedup with **Amdahl's law**
- [ ] Define a **data race** and explain why it's UB rather than "just a wrong number"
- [ ] Manage thread lifetime with **`std::jthread`**; cancel cooperatively with `stop_token` / `stop_source` / `stop_callback`
- [ ] Use `scoped_lock` (multi-lock deadlock avoidance), `unique_lock` and `shared_mutex`
- [ ] Write condition-variable code that survives **spurious wakeups** and lost notifications; use `condition_variable_any` with stop tokens
- [ ] Coordinate with `latch`, `barrier` (including `arrive_and_drop`) and counting/binary semaphores
- [ ] Move results across threads with `promise`/`future`, `packaged_task`, `async(std::launch::async)`, `shared_future`
- [ ] Use `std::atomic` only for trivially copyable types, check `is_always_lock_free`, and pick memory orders deliberately
- [ ] Design with **state isolation and message passing** (actors, per-core shards) to avoid locks altogether

## Reading order

| # | Note | Topic |
|---|------|-------|
| 1 | [Why concurrency? Amdahl's law & data races](01-why-concurrency-amdahl-and-data-races.md) | objectives, serial bottlenecks, UB |
| 2 | [Thread lifecycle: `jthread` & cancellation](02-thread-lifecycle-jthread-and-cancellation.md) | `jthread`, `stop_token`, `stop_source`, `stop_callback`, `condition_variable_any` |
| 3 | [Mutexes & RAII locks](03-mutexes-and-raii-locks.md) | `scoped_lock`, `unique_lock`, `shared_mutex`, deadlock |
| 4 | [Condition variables](04-condition-variables.md) | predicates, spurious wakeups, notify outside the lock |
| 5 | [Latch, barrier, semaphores](05-latch-barrier-semaphore.md) | C++20 coordination primitives |
| 6 | [Futures, promises & tasks](06-futures-promises-and-tasks.md) | `promise`, `packaged_task`, `async` policies, `shared_future` |
| 7 | [Atomics & memory ordering](07-atomics-and-memory-ordering.md) | lock-freedom, acquire/release, false sharing, SPSC ring |
| 8 | [Message passing & state isolation](08-message-passing-and-state-isolation.md) | actors, mailboxes, sharding |

Every code block in these notes is pulled from [`exercises/10-concurrency/`](../../exercises/10-concurrency/) by
`tools/sync_snippets.py`, and CI builds and runs it under **ThreadSanitizer**.

### The companion playlist guide

The [concurrency guide](../../reference/concurrency-guide.md) follows the video series episode by episode and is a good
second pass: [§3 First Thread with `std::thread`](../../reference/concurrency-guide.md#3-first-thread-with-stdthread) · [§6 `std::jthread` — RAII Threads (C++20)](../../reference/concurrency-guide.md#6-stdjthread--raii-threads-c20) · [§8 `std::mutex` and Critical Sections](../../reference/concurrency-guide.md#8-stdmutex-and-critical-sections) · [§9 `std::lock_guard` — RAII for Locks](../../reference/concurrency-guide.md#9-stdlock_guard--raii-for-locks) · [§11 Deadlock and How to Avoid It](../../reference/concurrency-guide.md#11-deadlock-and-how-to-avoid-it) · [§12 Condition Variables and `std::unique_lock`](../../reference/concurrency-guide.md#12-condition-variables-and-stdunique_lock) · [§13 `std::atomic` — Lock-Free Shared Values](../../reference/concurrency-guide.md#13-stdatomic--lock-free-shared-values) · [§14 `std::async` and `std::future` — Tasks, Not Threads](../../reference/concurrency-guide.md#14-stdasync-and-stdfuture--tasks-not-threads) · [§16 ThreadSanitizer (TSan) — Catching Data Races](../../reference/concurrency-guide.md#16-threadsanitizer-tsan--catching-data-races) · [§18 Idioms, Pitfalls & Best Practices Cheat Sheet](../../reference/concurrency-guide.md#18-idioms-pitfalls--best-practices-cheat-sheet)

## More material

- **Playlist example code:** [`stdthread.cpp`](../../exercises/playlist-examples/stdthread.cpp) · [`stdtrylock.cpp`](../../exercises/playlist-examples/stdtrylock.cpp) · [`stdasync.cpp`](../../exercises/playlist-examples/stdasync.cpp) · [`stdfuture.cpp`](../../exercises/playlist-examples/stdfuture.cpp) (see the [examples index](../../exercises/playlist-examples/README.md) for trainer's notes)
- **Modern C++ Study Guide (single-file course):** [§56 Concurrency: Threads, Mutexes, Atomics](../../reference/modern-cpp-study-guide.md#56-concurrency-threads-mutexes-atomics)
- **Senior Interview & Design Companion (go deeper):** [Part VI: Concurrency at Depth](../../reference/senior-cpp-interview-design-companion.md#part-vi--concurrency-at-depth)
- **Related repo:** *Inside the Linux Kernel* (SystemProgramming, private repo) covers what sits under these primitives: [ch. 7 Threads & futexes](https://github.com/pravinadin/SystemProgramming/blob/main/book/07-threads-and-futexes.md), [ch. 4 epoll, io_uring & block I/O](https://github.com/pravinadin/SystemProgramming/blob/main/book/04-epoll-io-uring-block.md), [ch. 11 Time & timers](https://github.com/pravinadin/SystemProgramming/blob/main/book/11-time-and-timers.md).

## The toolkit, top-down

```
Prefer ───────────────────────────────────────────────────────────────▶ Last resort
 no sharing      immutable data    message passing     mutex/CV/latch/     atomics with
 (per-thread,    (const, shared    (queues, actors,    barrier/semaphore   explicit memory
  per-core)       snapshots)        futures)                               orders
```

## Kernel ↔ C++ map

| Linux kernel | C++20 |
|---|---|
| `kthread_run` / `kthread_stop` / `kthread_should_stop` | `std::jthread` / `~jthread` (`request_stop` + `join`) / `stop_token::stop_requested` |
| `struct mutex`, `mutex_lock` | `std::mutex`, `std::scoped_lock` |
| `guard(mutex)(&m)` (`cleanup.h`) | `std::scoped_lock lk{m};` |
| `spinlock_t` | none in the standard (write one with `std::atomic_flag`; rarely right in user space) |
| `rw_semaphore` / `rwlock_t` | `std::shared_mutex` |
| `wait_event(wq, cond)` / `wake_up(&wq)` | `cv.wait(lk, pred)` / `cv.notify_one()` |
| `struct completion` | `std::latch{1}`, or `std::promise<void>` + `future` |
| `struct semaphore` (`down`/`up`) | `std::counting_semaphore` (`acquire`/`release`) |
| `atomic_t`, `atomic_inc_return` | `std::atomic<int>`, `fetch_add` |
| `smp_load_acquire` / `smp_store_release` / `smp_mb` | `load(acquire)` / `store(release)` / `atomic_thread_fence(seq_cst)` |
| `READ_ONCE` / `WRITE_ONCE` | `load(relaxed)` / `store(relaxed)` |
| `kfifo` (single reader and writer) | SPSC ring with acquire/release (note 7) |
| per-CPU variables | `thread_local`, or per-shard state owned by one thread |
| RCU | `std::atomic<std::shared_ptr<const T>>` today; `<rcu>` and hazard pointers in C++26 |
| lockdep / KCSAN | Clang `-Wthread-safety` annotations / ThreadSanitizer |

## Lab

[`exercises/10-concurrency/`](../../exercises/10-concurrency/) has eight programs, one per note. After reading each note,
**close it and rewrite the program from memory**, then run it under TSan:

```bash
cmake -S exercises -B build-tsan -DSANITIZER=tsan && cmake --build build-tsan -j
cd build-tsan && ctest -R conc_ --output-on-failure
```

Exercises, in increasing difficulty:

1. **Amdahl:** profile a fork/join loop that re-creates threads every iteration, then switch it to a `std::barrier`. Measure the change.
2. **Cancellation:** add `stop_callback`-based shutdown to a blocking `accept()` loop (hint: `shutdown(listen_fd, SHUT_RD)` from the callback).
3. **Bounded queue:** add `try_push_for(timeout)` and a `close()` that wakes all waiters and makes `pop()` return `std::nullopt`.
4. **Thread pool:** N `jthread`s pulling `std::packaged_task<void()>` from the bounded queue; `submit(f) -> std::future<R>`.
5. **Semaphore:** limit concurrent outbound connections in the pool to K with `counting_semaphore`.
6. **Atomics:** turn the SPSC ring into MPSC with a CAS on `head_`. Then explain the ABA problem and why the SPSC version doesn't have it.
7. **Actor:** shard the `RibActor` into 4 actors by `hash(prefix) % 4`. How does a lookup that covers all shards work?

## Self-check (rapid fire)

<details><summary>Which primitive: "wait until all 8 workers have loaded their config, once"?</summary>`std::latch{8}`</details>
<details><summary>Which primitive: "simulation step k+1 must not start until every worker finishes step k"?</summary>`std::barrier`, with the buffer swap in its completion function</details>
<details><summary>Which primitive: "at most 16 in-flight RPCs"?</summary>`std::counting_semaphore<16>`</details>
<details><summary>Which primitive: "one-shot result or error from a background thread"?</summary>`std::promise`/`std::future` (or `std::async(std::launch::async, …)`)</details>
<details><summary>Which primitive: "several threads must read the same result"?</summary>`std::shared_future`</details>
<details><summary>Which primitive: "lock two accounts without deadlock"?</summary>`std::scoped_lock{a.m, b.m}`</details>
<details><summary>Which primitive: "let a thread blocked in <code>poll()</code> be cancelled"?</summary>A `std::stop_callback` that writes to an eventfd the poll set includes</details>

**Next:** [Module 11 · Design, Idioms & API Engineering](../11-design-and-api/README.md)
