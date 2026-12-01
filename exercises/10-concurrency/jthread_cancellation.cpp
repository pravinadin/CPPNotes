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
