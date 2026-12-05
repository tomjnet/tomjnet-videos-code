// Interrupts vs Busy Polling in 8 Minutes - slide 8: measuring p50, p99 and cpu time
// Build: make 08_measure
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <time.h>
#endif

static std::int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// CPU time of the calling thread only. std::clock adds the producer thread; this one isolates the consumer.
static double thread_cpu_ms() {
#if defined(__linux__)
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) {
        return 1000.0 * static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) / 1e6;
    }
#endif
    return -1.0;                                  // this number needs Linux
}

// The producer: bursts of 20 events, 20 us apart, then 2 ms of silence. The same traffic for every strategy.
template <class Taken, class Post>
static void produce(int events, Taken taken, Post post) {
    for (int e = 0; e < events; ++e) {
        while (!taken()) std::this_thread::yield();
        if (e % 20 == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } else {
            const std::int64_t until = now_ns() + 20000;
            while (now_ns() < until) {}
        }
        post();
    }
}

enum class Strategy { blocking, spinning, hybrid };

static double g_consumer_cpu_ms = -1.0;           // written by run(), read by report()

// One mailbox for the three consumers: an atomic stamp (0 means no event) plus a mutex and a condition
// variable for the ones that sleep. The producer always stores under the mutex, so no wakeup is lost.
static std::vector<std::int64_t> run(Strategy strategy, int events) {
    std::mutex m;
    std::condition_variable cv;
    std::atomic<std::int64_t> sent_ns{0};
    const std::int64_t spin_budget_ns = strategy == Strategy::hybrid ? 50000 : 0;
    std::vector<std::int64_t> lat;
    lat.reserve(static_cast<std::size_t>(events));

    std::thread producer([&] {
        produce(events,
                [&] { return sent_ns.load() == 0; },
                [&] {
                    if (strategy == Strategy::spinning) {
                        sent_ns.store(now_ns());                         // no system call at all
                    } else {
                        { std::lock_guard g(m); sent_ns.store(now_ns()); }
                        cv.notify_one();
                    }
                });
    });

    const double cpu_before = thread_cpu_ms();
    for (int got = 0; got < events; ++got) {
        std::int64_t sent = 0;
        if (strategy == Strategy::spinning) {
            while ((sent = sent_ns.load(std::memory_order_acquire)) == 0) {}
        } else {
            const std::int64_t give_up = now_ns() + spin_budget_ns;      // blocking: a budget of zero
            while (spin_budget_ns > 0 && (sent = sent_ns.load()) == 0 && now_ns() < give_up) {}
            if (sent == 0) {
                std::unique_lock lock(m);
                cv.wait(lock, [&] { return sent_ns.load() != 0; });
                sent = sent_ns.load();
            }
        }
        lat.push_back(now_ns() - sent);
        sent_ns.store(0, std::memory_order_release);
    }
    const double cpu_after = thread_cpu_ms();
    producer.join();
    g_consumer_cpu_ms = cpu_before < 0.0 ? -1.0 : cpu_after - cpu_before;
    return lat;
}

static void report(const char* name, std::int64_t p50, std::int64_t p99, double cpu_ms) {
    std::cout << std::left << std::setw(10) << name << std::right
              << " p50 " << std::setw(9) << p50 << " ns   p99 " << std::setw(9) << p99 << " ns   std::clock "
              << std::fixed << std::setprecision(1) << std::setw(8) << cpu_ms << " ms   consumer thread ";
    if (g_consumer_cpu_ms < 0.0) std::cout << "n/a (needs Linux)\n";
    else std::cout << std::setw(8) << g_consumer_cpu_ms << " ms\n";
}

int main() {
    struct Case { Strategy strategy; const char* name; };
    const Case cases[] = {{Strategy::blocking, "blocking"}, {Strategy::spinning, "spinning"}, {Strategy::hybrid, "hybrid"}};

    std::cout << "2000 events per strategy, bursts of 20, this machine\n";
    bool ok = true;
    for (const Case& c : cases) {
        const Strategy strategy = c.strategy;
        const char* name = c.name;

        // one run per strategy: 2000 events, then the distribution
        std::clock_t cpu0 = std::clock();           // CPU time, all threads
        auto lat = run(strategy, 2000);             // response times in ns
        std::clock_t cpu1 = std::clock();
        std::sort(lat.begin(), lat.end());
        auto p50 = lat[lat.size() / 2];             // the typical wake
        auto p99 = lat[lat.size() * 99 / 100];      // the tail
        double cpu_ms = 1000.0 * double(cpu1 - cpu0) / CLOCKS_PER_SEC;
        report(name, p50, p99, cpu_ms);             // compare all three

        ok = ok && lat.size() == 2000;
    }

#if defined(_WIN32)
    std::cout << "note: on Windows std::clock is wall clock time, not CPU time; read the CPU columns on Linux\n";
#else
    std::cout << "std::clock is the CPU time of the whole process (producer plus consumer);\n"
                 "the last column is the consumer alone: near zero when it sleeps, the whole run when it spins\n";
#endif
    std::cout << "expect: blocking in microseconds, spinning in nanoseconds, hybrid with the p50 of the\n"
                 "spinner and the p99 of the blocker. Never trust one run: repeat it and compare distributions\n";
    return ok ? 0 : 1;
}
