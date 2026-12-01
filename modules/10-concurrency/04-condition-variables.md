# Condition variables

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Mutexes & RAII locks](03-mutexes-and-raii-locks.md) · [Latch, barrier, semaphores](05-latch-barrier-semaphore.md) →

A condition variable lets a thread **sleep until a condition on shared state may have changed**,
instead of burning a CPU in a busy-wait (`while (!ready) {}`) or polling with `sleep_for`.

## The three rules

1. **Always wait with a predicate.** `cv.wait(lk, [&]{ return !q.empty(); });` is a loop:
   `while (!pred()) cv.wait(lk);`. This protects you from
   - **spurious wakeups** (the OS or the implementation may wake you for no reason), and
   - **stolen wakeups** (another consumer grabbed the item between the notify and your reacquiring the lock).
2. **Change the shared state under the same mutex** that the waiters use, even if the state is
   "just a bool". Otherwise the wakeup can be **lost**: the waiter checks the predicate, you set the flag and notify,
   and *then* the waiter goes to sleep and never wakes.
3. **Notify after releasing the lock** (usually). If you notify while holding the mutex, the woken thread
   wakes up, finds the mutex still locked, and goes straight back to sleep ("hurry up and wait"). Unlocking first
   avoids that extra context switch.
   - *Exception:* if the waiter may **destroy the condition variable** as soon as it sees the
     predicate true (the CV lives in the waiter's stack frame or in an object it frees), notify **while holding the
     lock**. Otherwise you may call `notify_one()` on a destroyed object.

## `condition_variable` vs `condition_variable_any`

| | `std::condition_variable` | `std::condition_variable_any` |
|---|---|---|
| Lock type | only `std::unique_lock<std::mutex>` | any *BasicLockable* (`shared_lock`, your own spinlock, …) |
| Interruptible by `std::stop_token` | no | **yes**: `wait(lk, token, pred)` returns `false` on stop |
| Cost | lowest (maps directly onto the pthread condvar / futex) | slightly heavier (internal mutex) |

## A bounded blocking queue

Two condition variables: producers wait on `not_full`, consumers wait on `not_empty`.

<!-- snippet: ../../exercises/10-concurrency/condition_variable.cpp -->
*Source: [`exercises/10-concurrency/condition_variable.cpp`](../../exercises/10-concurrency/condition_variable.cpp). Built and run by CI.*

```cpp
// Bounded blocking queue: two condition variables, predicate waits, notify after unlock.
#include <cassert>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

template <class T>
class BoundedQueue {
public:
    explicit BoundedQueue(std::size_t cap) : cap_{cap} {}

    void push(T v) {
        {
            std::unique_lock lk{m_};
            // Predicate form == while (!pred()) wait(lk); handles spurious and stolen wakeups.
            not_full_.wait(lk, [&] { return q_.size() < cap_; });
            q_.push_back(std::move(v));
        }                                  // unlock first ...
        not_empty_.notify_one();           // ... so the woken consumer can take the mutex at once
    }

    T pop() {
        T v;
        {
            std::unique_lock lk{m_};
            not_empty_.wait(lk, [&] { return !q_.empty(); });
            v = std::move(q_.front());
            q_.pop_front();
        }
        not_full_.notify_one();
        return v;
    }

private:
    std::mutex m_;
    std::condition_variable not_full_, not_empty_;
    std::deque<T> q_;
    const std::size_t cap_;
};

int main() {
    constexpr int kProducers = 4, kPerProducer = 25000;
    BoundedQueue<int> q{64};
    long long sum = 0;
    {
        std::jthread consumer{[&] {
            for (int i = 0; i < kProducers * kPerProducer; ++i) sum += q.pop();
        }};
        std::vector<std::jthread> producers;
        for (int p = 0; p < kProducers; ++p)
            producers.emplace_back([&] { for (int i = 1; i <= kPerProducer; ++i) q.push(i); });
    }
    const long long expect = 1LL * kProducers * kPerProducer * (kPerProducer + 1) / 2;
    assert(sum == expect);
    std::printf("[condvar] consumed %d items, sum=%lld (expected %lld)\n",
                kProducers * kPerProducer, sum, expect);
}
```
<!-- /snippet -->

> **Kernel lens:** `wait_event(wq, condition)` / `wake_up(&wq)` follow the same discipline.
> The macro re-checks `condition` in a loop after every wakeup, and the waker must update the state
> *before* waking (with the right barriers, which `wake_up()` provides). The Linux implementation of
> `std::condition_variable` (glibc) is built on **futexes**: the uncontended paths never enter the kernel.

## Self-check

<details><summary>1. Why is <code>if (q.empty()) cv.wait(lk);</code> a bug?</summary>

After a spurious or stolen wakeup the queue may still be empty, and you then pop from an empty queue. The check must be a loop; the predicate overload is that loop.
</details>

<details><summary>2. The flag is <code>std::atomic&lt;bool&gt;</code>. Can I set it without taking the mutex before calling notify?</summary>

No. The waiter can check the flag, then you set it and notify before the waiter has gone to sleep, and the wakeup is lost. Set it while holding the mutex (it may then be a plain bool), and notify after.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Mutexes & RAII locks](03-mutexes-and-raii-locks.md) · [Latch, barrier, semaphores](05-latch-barrier-semaphore.md) →
