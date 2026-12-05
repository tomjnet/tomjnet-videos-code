// Interrupts vs Busy Polling in 8 Minutes - slide 5: the blocking consumer
// Build: make 05_blocking_consumer
#include <algorithm>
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
            std::this_thread::sleep_for(std::chrono::milliseconds(2));   // quiet: the consumer falls asleep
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
    std::mutex m;
    std::condition_variable cv;
    bool ready = false;               // guarded by m
    std::int64_t sent_ns = 0;         // guarded by m
    std::vector<std::int64_t> lat;
    lat.reserve(static_cast<std::size_t>(events));

    std::thread producer([&] {        // added for the program: the slide shows it as a comment
        produce(events,
                [&] { std::lock_guard g(m); return !ready; },
                [&] {
                    { std::lock_guard g(m); sent_ns = now_ns(); ready = true; }
                    cv.notify_one();               // wakes the sleeper
                });
    });

    {
        // blocking wait: the thread sleeps, 0 percent CPU while idle
        // wake cost: a system call, the scheduler, maybe a C-state exit
        std::unique_lock lock(m);
        for (int got = 0; got < events; ++got) {
            cv.wait(lock, [&] { return ready; });   // sleeps in the kernel
            auto woke = now_ns();                   // first line after wake
            lat.push_back(woke - sent_ns);          // microseconds, typical
            ready = false;
        }
        // producer: { std::lock_guard g(m); sent_ns = now_ns(); ready = true; }
        //           cv.notify_one();               // wakes the sleeper
    }
    producer.join();

    if (lat.size() != static_cast<std::size_t>(events)) {
        std::cout << "lost events: " << lat.size() << " of " << events << "\n";
        return 1;
    }
    print_distribution("blocking consumer (condition variable)", lat);
    std::cout << "every response includes a notify, a scheduler wakeup and maybe a C-state exit:\n"
                 "expect microseconds on real hardware, then compare with 06_spinning_consumer\n";
    return 0;
}
