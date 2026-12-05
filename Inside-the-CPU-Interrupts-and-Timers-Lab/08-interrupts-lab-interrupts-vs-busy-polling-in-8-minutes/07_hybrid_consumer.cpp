// Interrupts vs Busy Polling in 8 Minutes - slide 7: hybrid: spin, then block
// Build: make 07_hybrid_consumer
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

static std::int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The producer of every sample in this folder: bursts of 20 events, 20 us apart, then 2 ms of silence.
// taken() says the previous event was consumed, post() stamps and sends the next one.
template <class Taken, class Post>
static void produce(int events, Taken taken, Post post) {
    for (int e = 0; e < events; ++e) {
        while (!taken()) std::this_thread::yield();
        if (e % 20 == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));   // quiet: longer than the spin budget
        } else {
            const std::int64_t until = now_ns() + 20000;                 // inside a burst: 20 us, inside the budget
            while (now_ns() < until) {}
        }
        post();
    }
}

static void print_distribution(const char* name, std::vector<std::int64_t> lat) {
    std::sort(lat.begin(), lat.end());
    std::cout << name << ": " << lat.size() << " events, this machine\n"
              << "  min " << lat.front() << " ns, p50 " << lat[lat.size() / 2]
              << " ns, p99 " << lat[lat.size() * 99 / 100] << " ns, max " << lat.back() << " ns\n";
}

int main() {
    const int events = 2000;
    const std::int64_t spin_budget_ns = 50000;
    std::mutex m;
    std::condition_variable cv;
    std::atomic<std::int64_t> sent_ns{0};       // 0 means no event
    std::vector<std::int64_t> lat;
    lat.reserve(static_cast<std::size_t>(events));
    int caught_spinning = 0;
    int paid_a_wake = 0;

    std::thread producer([&] {
        produce(events,
                [&] { return sent_ns.load() == 0; },
                [&] {
                    { std::lock_guard g(m); sent_ns.store(now_ns()); }   // under the mutex: no lost wakeup
                    cv.notify_one();
                });
    });

    for (int got = 0; got < events; ++got) {
        // hybrid: spin for a short budget, then block
        std::int64_t sent = 0;
        auto give_up = now_ns() + spin_budget_ns;   // about one wake: 50 us
        while ((sent = sent_ns.load()) == 0 && now_ns() < give_up) {}
        if (sent == 0) {                            // quiet: stop burning
            std::unique_lock lock(m);
            cv.wait(lock, [&] { return sent_ns.load() != 0; });
            sent = sent_ns.load();                  // pays the wake once
            ++paid_a_wake;
        } else {
            ++caught_spinning;
        }
        lat.push_back(now_ns() - sent);
        sent_ns.store(0);
    }
    producer.join();

    if (lat.size() != static_cast<std::size_t>(events)) {
        std::cout << "lost events: " << lat.size() << " of " << events << "\n";
        return 1;
    }
    print_distribution("hybrid consumer (spin 50 us, then block)", lat);
    std::cout << "  caught while spinning: " << caught_spinning << ", paid a wake: " << paid_a_wake << "\n"
              << "the first event of each burst arrives after 2 ms of silence and pays the wake;\n"
                 "the other 19 land inside the budget, so p50 looks like the spinner and p99 like the blocker\n";
    return 0;
}
