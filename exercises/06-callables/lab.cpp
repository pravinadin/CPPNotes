// Lab 06: an event dispatcher / timer wheel driven by callables.
// Function pointers vs functors vs lambdas vs std::function; capture lifetime traps.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class TimerWheel {
public:
    using Callback = std::function<void()>;           // type-erased: accepts any callable
    std::uint64_t schedule(std::uint64_t at_tick, Callback cb) {
        timers_.emplace(at_tick, Entry{next_id_, std::move(cb)});
        return next_id_++;
    }
    void advance_to(std::uint64_t tick) {
        while (!timers_.empty() && timers_.begin()->first <= tick) {
            auto node = timers_.extract(timers_.begin());   // remove first: a callback may reschedule
            node.mapped().cb();
        }
    }
private:
    struct Entry { std::uint64_t id; Callback cb; };
    std::multimap<std::uint64_t, Entry> timers_;
    std::uint64_t next_id_ = 1;
};

static int g_c_style_calls = 0;
void c_style_handler() { ++g_c_style_calls; }        // a plain function pointer converts too

struct RetransmitCounter {                            // a functor carries state
    int* count;
    void operator()() const { ++*count; }
};

class Session : public std::enable_shared_from_this<Session> {
public:
    explicit Session(TimerWheel& w) : wheel_{w} {}
    void arm_keepalive(std::uint64_t now) {
        // DANGER: [this] dangles if the session dies before the timer fires.
        // SAFE:   capture a weak_ptr and check that the session is still alive.
        wheel_.schedule(now + 30, [weak = weak_from_this(), now] {
            if (auto self = weak.lock()) self->on_keepalive(now + 30);
        });
    }
    int keepalives = 0;
private:
    void on_keepalive(std::uint64_t now) { ++keepalives; arm_keepalive(now); }   // re-arm
    TimerWheel& wheel_;
};

int main() {
    TimerWheel w;
    int retransmits = 0;
    std::vector<std::string> log;

    w.schedule(5, c_style_handler);
    w.schedule(10, RetransmitCounter{&retransmits});
    w.schedule(10, [&log] { log.push_back("lambda by ref"); });
    std::string tag = "init-copy";
    w.schedule(15, [tag = std::move(tag), &log] { log.push_back(tag); });   // C++14 init-capture (moves)

    auto s = std::make_shared<Session>(w);
    s->arm_keepalive(0);
    w.advance_to(100);              // keepalives fire at 30, 60, 90
    assert(g_c_style_calls == 1 && retransmits == 1);
    assert(log.size() == 2 && log[1] == "init-copy");
    assert(s->keepalives == 3);

    s.reset();                      // the session dies while its timer at tick 120 is still pending
    w.advance_to(200);              // the weak_ptr check makes this safe (a [this] capture would be UAF)

    // A captureless lambda converts to a function pointer; a capturing one doesn't.
    void (*fp)() = [] { ++g_c_style_calls; };
    fp();
    assert(g_c_style_calls == 2);

    // A generic lambda is a functor with a template operator().
    auto add = [](auto a, auto b) { return a + b; };
    static_assert(sizeof(add) == 1);   // no captures: an empty class
    assert(add(2, 3) == 5 && add(std::string{"a"}, "b") == "ab");
    std::puts("lab06: all checks passed");
}
