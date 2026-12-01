# State isolation & message passing (the actor pattern)

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Atomics & memory ordering](07-atomics-and-memory-ordering.md)

Every primitive in this module exists to manage **shared mutable state**. The strongest design
move is to **not have any**:

> *Don't communicate by sharing memory; share memory by communicating.*

- Each piece of mutable state is **owned by exactly one thread** (an *actor*, a *shard*, an *event loop*).
- Other threads never touch it. They **send a message** (a command or a query) through a **concurrent queue**.
- Replies come back as messages too, or through a `std::promise`/`std::future`.

What you gain: the state needs **no locks**, invariants are easy to reason about (a single thread mutates it),
and the only synchronized object left is the mailbox, which you can test once and reuse.
What it costs: a copy or move per message, queueing latency, and the risk of an unbounded mailbox
under overload (use a bounded queue and decide on a back-pressure policy).

## Example: a RIB actor

Four "BGP session" threads insert routes concurrently. A single actor thread owns the `std::map`.
Messages are a `std::variant` (see [std::variant](../05-types-casts-and-memory-layout/05-std-variant.md)),
dispatched with `std::visit`, and the mailbox wait is cancellable with a `stop_token`.

<!-- snippet: ../../exercises/10-concurrency/message_passing.cpp -->
*Source: [`exercises/10-concurrency/message_passing.cpp`](../../exercises/10-concurrency/message_passing.cpp). Built and run by CI.*

```cpp
// State isolation + message passing: an "actor" owns its state; other threads only send messages.
#include <cassert>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <type_traits>
#include <variant>
#include <vector>

template <class T>
class Mailbox {                                    // unbounded MPSC queue
public:
    void send(T m) {
        { std::lock_guard lk{mu_}; q_.push_back(std::move(m)); }
        cv_.notify_one();
    }
    std::optional<T> receive(std::stop_token st) {
        std::unique_lock lk{mu_};
        if (!cv_.wait(lk, st, [&] { return !q_.empty(); })) return std::nullopt;
        T m = std::move(q_.front());
        q_.pop_front();
        return m;
    }
private:
    std::mutex mu_;
    std::condition_variable_any cv_;
    std::deque<T> q_;
};

// Messages for a RIB (routing information base) actor.
struct AddRoute { std::string prefix; std::string nexthop; };
struct DelRoute { std::string prefix; };
struct Lookup   { std::string prefix; std::promise<std::optional<std::string>> reply; };
using RibMsg = std::variant<AddRoute, DelRoute, Lookup>;

class RibActor {
public:
    void add(std::string p, std::string nh) { box_.send(AddRoute{std::move(p), std::move(nh)}); }
    void del(std::string p)                 { box_.send(DelRoute{std::move(p)}); }
    std::future<std::optional<std::string>> lookup(std::string p) {
        Lookup q{std::move(p), {}};
        auto f = q.reply.get_future();
        box_.send(std::move(q));
        return f;
    }
private:
    void run(std::stop_token st) {
        while (auto msg = box_.receive(st)) {
            std::visit([this](auto& m) { handle(m); }, *msg);
        }
    }
    // Only the actor thread ever touches routes_: no lock is needed around the map.
    void handle(AddRoute& m) { routes_[m.prefix] = m.nexthop; }
    void handle(DelRoute& m) { routes_.erase(m.prefix); }
    void handle(Lookup& m) {
        auto it = routes_.find(m.prefix);
        m.reply.set_value(it == routes_.end() ? std::nullopt
                                              : std::optional<std::string>{it->second});
    }

    std::map<std::string, std::string> routes_;
    Mailbox<RibMsg> box_;
    std::jthread thread_{[this](std::stop_token st) { run(st); }};   // declared last: starts last
};

int main() {
    RibActor rib;
    {
        std::vector<std::jthread> peers;            // e.g. one thread per BGP session
        for (int i = 0; i < 4; ++i)
            peers.emplace_back([&rib, i] {
                for (int k = 0; k < 100; ++k)
                    rib.add("10." + std::to_string(i) + "." + std::to_string(k) + ".0/24",
                            "peer" + std::to_string(i));
            });
    }
    rib.del("10.0.0.0/24");
    auto hit  = rib.lookup("10.3.99.0/24").get();
    auto miss = rib.lookup("10.0.0.0/24").get();
    assert(hit && *hit == "peer3");
    assert(!miss);
    std::printf("[actor] 10.3.99.0/24 -> %s; deleted route correctly absent\n", hit->c_str());
}   // ~RibActor: thread_ is destroyed first -> request_stop() + join, then the map dies
```
<!-- /snippet -->

Things to notice:

- `routes_` has **no mutex**; only `run()` touches it.
- The `jthread` member is declared **last**, so it's destroyed **first**: it stops and joins before
  the map and mailbox it uses are destroyed.
- Queries return `std::future<std::optional<...>>`, so callers choose when to block.

## Where you see this in systems software

- **Per-CPU / per-queue sharding:** one RX queue per core (RSS), each polled by one thread (DPDK lcores,
  kernel NAPI per queue). Packets for a flow always land on the same core, so per-flow state needs no lock.
- **Routing daemons:** FRR's `zebra` receives route updates from `bgpd` and `ospfd` as *messages* (ZAPI over
  a socket) and is the single writer of the RIB, which it then pushes to the kernel over **netlink**, also a message channel.
- **Seastar / ScyllaDB:** "shared-nothing", one thread per core, with cross-core work done only by message passing.

## Self-check

<details><summary>1. In <code>RibActor</code>, what bug appears if <code>thread_</code> is declared first?</summary>

The thread starts before `routes_` and `box_` are constructed and may touch uninitialised members. At destruction it would be joined *after* they were destroyed, a use-after-destroy.
</details>

<details><summary>2. The mailbox grows without bound under a traffic burst. What are your options?</summary>

A bounded queue with blocking `send` (back-pressure), a non-blocking `try_send` that drops or counts the overflow, coalescing (keep only the newest update per prefix), or more shards.
</details>

---

> 📍 [Module 10 · Concurrency & the Memory Model](README.md) · ← [Atomics & memory ordering](07-atomics-and-memory-ordering.md)
