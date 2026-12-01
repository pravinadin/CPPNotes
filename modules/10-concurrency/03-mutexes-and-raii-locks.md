# Mutual exclusion & RAII lock management

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Thread lifecycle: jthread & cancellation](02-thread-lifecycle-jthread-and-cancellation.md) · [Condition variables](04-condition-variables.md) →

A mutex **serializes** execution: while one thread is in the critical section, the others wait.
That's correct, but it's the "serial fraction" from [Amdahl's law](01-why-concurrency-amdahl-and-data-races.md).
So use mutexes **sparingly**: keep critical sections short, never do I/O or call unknown code while
holding a lock, and prefer designs that don't share mutable state at all.

## The lock wrappers

| Wrapper | Use it for |
|---------|-----------|
| `std::scoped_lock` (C++17) | **The default.** Locks one *or several* mutexes for a scope. With several, it uses a deadlock-avoidance algorithm (`std::lock`: lock one, try-lock the rest, back off and retry). |
| `std::lock_guard` | A single mutex; the older equivalent of `scoped_lock`. |
| `std::unique_lock` | When you need **flexibility**: `unlock()`/`lock()` mid-scope, `defer_lock`, `try_to_lock`, timed locking, moving ownership. **Required by `std::condition_variable`.** |
| `std::shared_lock` + `std::shared_mutex` | Reader/writer: many concurrent readers, exclusive writers. Pays off only for read-mostly data with *non-trivial* read sections. |

<!-- snippet: ../../exercises/10-concurrency/locks.cpp -->
*Source: [`exercises/10-concurrency/locks.cpp`](../../exercises/10-concurrency/locks.cpp). Built and run by CI.*

```cpp
// std::scoped_lock (multi-mutex deadlock avoidance), std::unique_lock, std::shared_mutex.
#include <cassert>
#include <cstdio>
#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <vector>

struct Account {
    std::mutex m;
    long balance = 1000;
};

// Two threads calling transfer(a,b) and transfer(b,a) at the same time would deadlock
// with two lock_guards. scoped_lock acquires both with a deadlock-avoidance algorithm.
void transfer(Account& from, Account& to, long amount) {
    if (&from == &to) return;
    std::scoped_lock lk{from.m, to.m};
    from.balance -= amount;
    to.balance += amount;
}

// unique_lock: deferred, manual, movable. Needed for condition variables and
// for code that must drop the lock before slow work.
long drain_then_log(Account& a) {
    std::unique_lock lk{a.m};
    long snapshot = a.balance;
    a.balance = 0;
    lk.unlock();                                   // don't hold the lock across I/O
    std::printf("[unique_lock] drained %ld\n", snapshot);
    return snapshot;
}

// Read-mostly table: many readers in parallel, writers exclusive.
class RouteTable {
public:
    void add(const std::string& prefix, const std::string& nh) {
        std::unique_lock lk{m_};                   // exclusive
        routes_[prefix] = nh;
    }
    std::optional<std::string> lookup(const std::string& prefix) const {
        std::shared_lock lk{m_};                   // shared
        auto it = routes_.find(prefix);
        if (it == routes_.end()) return std::nullopt;
        return it->second;
    }
private:
    mutable std::shared_mutex m_;
    std::map<std::string, std::string> routes_;
};

int main() {
    Account a, b;
    {
        std::vector<std::jthread> ts;
        for (int i = 0; i < 4; ++i) {
            ts.emplace_back([&] { for (int k = 0; k < 10000; ++k) transfer(a, b, 1); });
            ts.emplace_back([&] { for (int k = 0; k < 10000; ++k) transfer(b, a, 1); });
        }
    }
    assert(a.balance + b.balance == 2000);
    std::printf("[scoped_lock] no deadlock; a=%ld b=%ld total=%ld\n", a.balance, b.balance,
                a.balance + b.balance);

    drain_then_log(a);

    RouteTable rt;
    rt.add("10.0.0.0/8", "eth0");
    {
        std::vector<std::jthread> readers;
        for (int i = 0; i < 8; ++i)
            readers.emplace_back([&] { for (int k = 0; k < 1000; ++k) assert(rt.lookup("10.0.0.0/8")); });
        rt.add("192.168.0.0/16", "eth1");
    }
    std::printf("[shared_mutex] lookup -> %s\n", rt.lookup("192.168.0.0/16").value().c_str());
}
```
<!-- /snippet -->

## Deadlock checklist

1. **Lock ordering:** if code must hold A and B, *always* take them in the same global order, or let `scoped_lock` handle it.
2. **No callbacks under a lock:** calling user code (observers, virtual functions) while locked invites lock inversion.
3. **No blocking under a lock:** no I/O, no `join()`, no waiting on a future.
4. `std::mutex` is **not recursive**. Re-locking it on the same thread is undefined behaviour. If you think you need `recursive_mutex`, restructure the code (split a public locked API from private unlocked helpers).
5. Only the **owning thread** may unlock a mutex. (Semaphores don't have this rule; see [note 05](05-latch-barrier-semaphore.md).)

> **Kernel lens:** `scoped_lock`'s multi-lock is the user-space answer to what the kernel does by
> convention and checks with **lockdep**: `double_rq_lock()` in the scheduler orders the two run-queue
> locks by address. Kernel `struct mutex` has the same owner rule as `std::mutex`, and the
> rule against sleeping in atomic context is a stricter version of "never block under a spinlock".
> `std::shared_mutex` is the `rw_semaphore` / `rwlock_t` idea. For really read-mostly data the
> kernel goes further with **RCU** (C++26 adds `std::rcu` and hazard pointers).

## Self-check

<details><summary>1. Why can't a condition variable use <code>std::lock_guard</code>?</summary>

`wait()` has to unlock the mutex while sleeping and relock it on wakeup. Only `unique_lock` exposes that. `lock_guard` can't unlock.
</details>

<details><summary>2. Thread 1 runs <code>transfer(a,b)</code> and thread 2 runs <code>transfer(b,a)</code>, each with two lock_guards. What happens and how do you fix it?</summary>

ABBA deadlock: each holds one lock and waits forever for the other. Fix it with `std::scoped_lock lk{from.m, to.m};`, or a fixed global order (for example by address).
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Thread lifecycle: jthread & cancellation](02-thread-lifecycle-jthread-and-cancellation.md) · [Condition variables](04-condition-variables.md) →
