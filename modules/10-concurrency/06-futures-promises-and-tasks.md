# Asynchronous results: `future`, `promise`, `packaged_task`, `async`

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Latch, barrier, semaphores](05-latch-barrier-semaphore.md) · [Atomics & memory ordering](07-atomics-and-memory-ordering.md) →

These are **one-shot channels**: a single value *or* a single exception travels from a producer
thread to a consumer.

| Piece | Role |
|-------|------|
| `std::promise<T>` | The **write end**: `set_value(v)` or `set_exception(eptr)`, exactly once |
| `std::future<T>` | The **read end**: `get()` blocks, then returns the value or **rethrows** the exception. **Move-only, single consumer, `get()` once.** |
| `std::shared_future<T>` | Copyable read end: **many threads** may `wait()`/`get()` the same result (made with `fut.share()`) |
| `std::packaged_task<R(Args...)>` | Wraps a callable; calling the task stores its return value or exception in the linked future. **The building block of a thread pool.** |
| `std::async(policy, f, args...)` | Runs `f` and returns a future: the quickest way to get "a task, not a thread" |

## The `std::async` launch-policy trap

- `std::launch::async`: run on a **new thread** (guaranteed).
- `std::launch::deferred`: run **lazily on the thread that calls `get()`/`wait()`**. There's no concurrency.
- **No policy** (the default is `async | deferred`): the implementation chooses. Code that *assumes* parallelism
  (or uses thread-locals, or waits with `wait_for` in a loop) can quietly run serially or hang.
  **Pass `std::launch::async` explicitly** when you mean "in parallel".
- A future returned by `std::async` **blocks in its destructor** until the task finishes. So
  `std::async(std::launch::async, f);` with the result thrown away is synchronous.

<!-- snippet: ../../exercises/10-concurrency/futures.cpp -->
*Source: [`exercises/10-concurrency/futures.cpp`](../../exercises/10-concurrency/futures.cpp). Built and run by CI.*

```cpp
// std::promise / std::future, std::packaged_task, std::async launch policies, std::shared_future.
#include <cassert>
#include <cstdio>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

// 1. promise/future: a one-shot channel carrying a value OR an exception.
void demo_promise() {
    std::promise<int> p;
    std::future<int> f = p.get_future();
    std::jthread t{[p = std::move(p)]() mutable {
        try {
            throw std::runtime_error{"link down"};
        } catch (...) {
            p.set_exception(std::current_exception());   // travels to the waiting thread
        }
    }};
    try {
        f.get();
    } catch (const std::exception& e) {
        std::printf("[promise] exception crossed threads: %s\n", e.what());
    }
}

// 2. packaged_task: wraps a callable so its result goes into a future.
//    It's the building block of a thread pool: queue tasks, hand out futures.
void demo_packaged_task() {
    std::deque<std::packaged_task<int()>> work;
    std::vector<std::future<int>> results;
    for (int i = 1; i <= 4; ++i) {
        std::packaged_task<int()> task{[i] { return i * i; }};
        results.push_back(task.get_future());
        work.push_back(std::move(task));           // move-only
    }
    std::jthread worker{[&] { for (auto& t : work) t(); }};
    int sum = 0;
    for (auto& f : results) sum += f.get();
    assert(sum == 1 + 4 + 9 + 16);
    std::printf("[packaged_task] sum of squares = %d\n", sum);
}

// 3. std::async: without std::launch::async the implementation MAY run the task
//    deferred: lazily, on the thread that calls get(), with no concurrency.
void demo_async_policy() {
    auto caller = std::this_thread::get_id();
    auto eager = std::async(std::launch::async,    [] { return std::this_thread::get_id(); });
    auto lazy  = std::async(std::launch::deferred, [] { return std::this_thread::get_id(); });
    assert(eager.get() != caller);   // guaranteed: a new thread
    assert(lazy.get()  == caller);   // guaranteed: runs inside get() on this thread
    std::puts("[async] launch::async ran on a new thread; launch::deferred ran inside get()");
    // Gotcha: the future returned by std::async(launch::async, ...) blocks in its destructor.
    //   std::async(std::launch::async, f);   // temporary future -> this line is synchronous!
}

// 4. shared_future: many consumers wait on the same result (future is move-only, single get()).
void demo_shared_future() {
    std::promise<void> start;
    std::shared_future<void> go = start.get_future().share();
    std::atomic<int> ran{0};
    {
        std::vector<std::jthread> ws;
        for (int i = 0; i < 4; ++i)
            ws.emplace_back([go, &ran] { go.wait(); ran.fetch_add(1); });  // copy per thread
        start.set_value();                                                  // broadcast
    }
    assert(ran == 4);
    std::puts("[shared_future] one set_value() released 4 waiters");
}

int main() {
    demo_promise();
    demo_packaged_task();
    demo_async_policy();
    demo_shared_future();
}
```
<!-- /snippet -->

## Limits to know

- `std::future` has no continuations (`.then()`), no `when_all`/`when_any`, and no cancellation. For real
  task graphs use a thread pool with your own futures, or libraries (Intel TBB, Folly, `std::execution` senders/receivers in C++26).
- A `promise` destroyed without being set puts a `std::future_error` (`broken_promise`) into the future.

> **Kernel lens:** the closest kernel idea is a `struct completion` paired with a result slot,
> or an `io_uring` CQE carrying the result of a submitted request. User space mirrors the
> split: `packaged_task` is the "submission", the `future` is the "completion".

## Self-check

<details><summary>1. Three threads must all read the same configuration once it has loaded. Which type?</summary>

`std::shared_future<Config>`. A `std::future` is single-consumer, and calling `get()` a second time is undefined.
</details>

<details><summary>2. Why might <code>auto f = std::async(work); f.wait_for(0s)</code> in a loop never see <code>ready</code>?</summary>

With the default policy the task may be deferred. `wait_for` then returns `future_status::deferred` forever, because the task runs only when `get()` or `wait()` is called. Use `std::launch::async`.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Latch, barrier, semaphores](05-latch-barrier-semaphore.md) · [Atomics & memory ordering](07-atomics-and-memory-ordering.md) →
