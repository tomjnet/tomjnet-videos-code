// Interrupts vs Busy Polling in 8 Minutes - slide 6: the spinning consumer
// Build: make 06_spinning_consumer
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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
            std::this_thread::sleep_for(std::chrono::milliseconds(2));   // quiet: a blocking consumer would sleep
        } else {
            const std::int64_t until = now_ns() + 20000;                 // inside a burst: 20 us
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
    std::vector<std::int64_t> lat;
    lat.reserve(static_cast<std::size_t>(events));

    // busy polling: never sleeps, one core at 100 percent
    // wake cost: one cache line moving between two cores
    std::atomic<std::int64_t> sent_ns{0};       // 0 means no event

    std::thread producer([&] {                  // added for the program: the slide shows it as a comment
        produce(events,
                [&] { return sent_ns.load() == 0; },
                [&] { sent_ns.store(now_ns()); });       // no system call at all
    });

    for (int got = 0; got < events; ++got) {
        std::int64_t sent = 0;
        while ((sent = sent_ns.load(std::memory_order_acquire)) == 0) {
            // empty on purpose: x86 spin loops put a pause here
        }
        lat.push_back(now_ns() - sent);         // tens of nanoseconds
        sent_ns.store(0, std::memory_order_release);
    }
    // producer: sent_ns.store(now_ns());       // no system call at all
    producer.join();

    if (lat.size() != static_cast<std::size_t>(events)) {
        std::cout << "lost events: " << lat.size() << " of " << events << "\n";
        return 1;
    }
    print_distribution("spinning consumer (atomic flag)", lat);
    std::cout << "no system call and no scheduler on the path: expect well under a microsecond at p50.\n"
                 "the max is whatever interrupted a thread that never sleeps (timer tick, IRQ, another thread)\n";
    return 0;
}
