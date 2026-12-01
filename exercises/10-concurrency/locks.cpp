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
