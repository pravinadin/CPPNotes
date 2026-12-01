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
