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
