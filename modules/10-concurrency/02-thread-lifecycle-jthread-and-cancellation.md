# Thread lifecycle: `std::jthread`, stop tokens & cooperative cancellation

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Why concurrency? Amdahl's law & data races](01-why-concurrency-amdahl-and-data-races.md) · [Mutexes & RAII locks](03-mutexes-and-raii-locks.md) →

## `std::thread` vs `std::jthread`

| | `std::thread` (C++11) | `std::jthread` (C++20) |
|---|---|---|
| Destroyed while joinable | **`std::terminate()`** | calls `request_stop()`, then `join()` (RAII) |
| Built-in cancellation | none | owns a `std::stop_source`; passes a `std::stop_token` to your callable if its first parameter is one |
| Exception safety | you need a try/catch or a guard so you always join | automatic |

Use `std::jthread` by default. Use `detach()` (on either) almost never: a detached thread
outliving `main` that touches static objects is a classic shutdown crash.

## Cooperative cancellation

C++ has **no API to kill a thread**. Asynchronous termination (`pthread_cancel`, `TerminateThread`)
can stop a thread while it holds a lock or is halfway through an invariant. Cancellation is
*cooperative* instead:

- **`std::stop_source`**: the writer side. `request_stop()` sets the flag once; it's thread-safe and idempotent.
- **`std::stop_token`**: the reader side. A cheap, copyable handle. The thread checks
  `stop_requested()` at safe points.
- **`std::stop_callback`**: registers a function to run **when stop is requested**. It runs
  *synchronously on the thread that calls `request_stop()`*. If stop was already requested,
  it runs at once in the constructor, on the constructing thread. Destroying the callback deregisters it
  (and waits if it is running on another thread).

The callback is the bridge to **blocking calls the token can't see**: `poll()`, `read()`,
`accept()`, a third-party library's wait. You make the blocking call wakeable (an
eventfd, a self-pipe, `shutdown(fd)`, the library's own cancel API) and trigger it from the callback.

`std::condition_variable_any` has the bridge built in: `wait(lock, stop_token, pred)` returns
`false` when stop is requested.

<!-- snippet: ../../exercises/10-concurrency/jthread_cancellation.cpp -->
*Source: [`exercises/10-concurrency/jthread_cancellation.cpp`](../../exercises/10-concurrency/jthread_cancellation.cpp). Built and run by CI.*

```cpp
// std::jthread, std::stop_token / std::stop_source / std::stop_callback,
// and condition_variable_any's interruptible wait.
#include <atomic>
#include <cassert>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <vector>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

using namespace std::chrono_literals;

// 1. Polling a stop_token. jthread's destructor calls request_stop() and then join().
void demo_polling() {
    std::atomic<int> ticks{0};
    {
        std::jthread worker{[&](std::stop_token st) {
            while (!st.stop_requested()) {
                ticks.fetch_add(1, std::memory_order_relaxed);
                std::this_thread::sleep_for(1ms);
            }
        }};
        std::this_thread::sleep_for(20ms);
    }   // <- no join() needed; std::thread here would call std::terminate()
    std::printf("[polling] worker ran %d iterations, then stopped cleanly\n", ticks.load());
}

// 2. One stop_source fanned out to many threads (application-wide shutdown).
void demo_shared_source() {
    std::stop_source shutdown;
    std::atomic<int> exited{0};
    {
        std::vector<std::jthread> pool;
        for (int i = 0; i < 4; ++i)
            pool.emplace_back([tok = shutdown.get_token(), &exited] {   // copy of the token
                while (!tok.stop_requested()) std::this_thread::sleep_for(1ms);
                exited.fetch_add(1);
            });
        std::this_thread::sleep_for(5ms);
        shutdown.request_stop();                 // every token observes it
    }
    assert(exited == 4);
    std::puts("[stop_source] all 4 workers observed one shutdown request");
}

// 3. condition_variable_any + stop_token: the wait itself is interruptible.
void demo_interruptible_wait() {
    std::mutex m;
    std::condition_variable_any cv;
    std::queue<int> q;
    std::atomic<int> consumed{0};

    std::jthread consumer{[&](std::stop_token st) {
        std::unique_lock lk{m};
        for (;;) {
            // Returns false if a stop was requested before the predicate became true.
            if (!cv.wait(lk, st, [&] { return !q.empty(); })) return;
            q.pop();
            ++consumed;
        }
    }};
    for (int i = 0; i < 3; ++i) {
        { std::lock_guard lk{m}; q.push(i); }
        cv.notify_one();
    }
    while (consumed < 3) std::this_thread::sleep_for(1ms);
    consumer.request_stop();   // wakes the blocked wait() through an internal stop_callback
    consumer.join();
    std::printf("[cv_any] consumed %d items, then exited the wait on stop\n", consumed.load());
}

// 4. stop_callback bridges the token to a blocking OS call it can't see.
//    poll() would block forever on an idle fd; the callback writes to an eventfd
//    so poll() returns. The callback runs on the thread that calls request_stop().
void demo_stop_callback() {
    int data[2];
    if (pipe(data) != 0) { std::perror("pipe"); return; }       // stands in for an idle socket
    int wake = eventfd(0, EFD_CLOEXEC);
    assert(wake >= 0);

    std::jthread io{[&](std::stop_token st) {
        std::stop_callback on_stop{st, [wake] {
            std::uint64_t one = 1;
            [[maybe_unused]] auto n = write(wake, &one, sizeof one);
        }};
        pollfd fds[2] = {{data[0], POLLIN, 0}, {wake, POLLIN, 0}};
        while (!st.stop_requested()) {
            int n = poll(fds, 2, -1);                 // infinite timeout: no busy loop
            if (n < 0 && errno == EINTR) continue;
            if (fds[1].revents & POLLIN) break;       // woken for shutdown
            // ... fds[0] readable: read and process a datagram ...
        }
        std::puts("[stop_callback] blocking poll() aborted cleanly");
    }};
    std::this_thread::sleep_for(10ms);
    io.request_stop();
    io.join();
    close(data[0]); close(data[1]); close(wake);
}

int main() {
    demo_polling();
    demo_shared_source();
    demo_interruptible_wait();
    demo_stop_callback();
}
```
<!-- /snippet -->

## Pitfalls

- **Member order matters.** A `jthread` member whose lambda uses other members must be declared
  **last**. It's then constructed after them and destroyed (stopped and joined) before them.
  See `RibActor` in [note 08](08-message-passing-and-state-isolation.md).
- `jthread` only *requests* a stop. A thread that never checks its token, or is blocked in a
  call nobody wakes, makes the destructor **hang**. Every blocking call needs a wakeup path.
- A `stop_callback` must be quick and must not throw: it runs inside `request_stop()` on someone else's thread.
- Plain `std::condition_variable` does **not** accept a token. Use `condition_variable_any`.

> **Kernel lens:** this is the kthread model. `kthread_should_stop()` is `stop_requested()`;
> `kthread_stop()` sets the flag, **wakes** the thread, and waits for it to exit, which is
> exactly what `~jthread` does. In user space, the eventfd-plus-`poll()` wakeup in the example is the
> standard pattern for event loops (libevent, FRR's thread library, …).

## Self-check

<details><summary>1. What happens if a <code>std::thread</code> goes out of scope while still joinable?</summary>

`std::terminate()` is called. `std::jthread` requests a stop and joins instead.
</details>

<details><summary>2. Which thread runs a <code>stop_callback</code>'s function?</summary>

The thread that calls `request_stop()`. If stop was already requested when the callback is constructed, the constructing thread runs it immediately.
</details>

<details><summary>3. Your <code>jthread</code> destructor hangs at shutdown. What are the two usual causes?</summary>

(a) The loop never checks `stop_requested()`. (b) The thread is stuck in a blocking call (a `read`, a `cv.wait` without a token) that nothing wakes. Use `condition_variable_any` with the token, or a `stop_callback` that wakes the call.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Why concurrency? Amdahl's law & data races](01-why-concurrency-amdahl-and-data-races.md) · [Mutexes & RAII locks](03-mutexes-and-raii-locks.md) →
