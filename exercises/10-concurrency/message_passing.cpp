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
