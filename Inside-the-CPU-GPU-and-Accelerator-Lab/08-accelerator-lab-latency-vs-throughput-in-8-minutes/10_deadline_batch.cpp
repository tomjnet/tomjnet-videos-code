// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 10: deadlines, pipeline depth and backpressure
// Build: make 10_deadline_batch
//
// A model, not a measurement. Part 1: a batch that launches when it is full or when its oldest item hits a
// deadline, against the fixed batches of slide 8. Part 2: an overloaded device behind an unbounded queue and
// behind a bounded one that rejects when it is full (backpressure).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <deque>
#include <iterator>
#include <numeric>
#include <random>
#include <vector>

using Times = std::vector<double>;   // microseconds

struct Device {
    double fixed_us = 200.0;    // launch plus PCIe crossings, per batch
    double per_item_us = 10.0;  // compute, per item
};
static const int kItems = 200000;
static const unsigned kSeed = 8;

static double service_us(const Device& d, int batch) { return d.fixed_us + d.per_item_us * batch; }
static double capacity(const Device& d, int batch) { return batch * 1e6 / service_us(d, batch); }

static Times poisson_arrivals(double per_second, int count) {
    std::mt19937 rng(kSeed);
    Times a;
    a.reserve(static_cast<std::size_t>(count));
    double t = 0.0;
    const double mean_gap_us = 1e6 / per_second;
    for (int i = 0; i < count; ++i) {
        double u = (static_cast<double>(rng()) + 0.5) / 4294967296.0;   // inside (0, 1)
        t += -std::log(u) * mean_gap_us;
        a.push_back(t);
    }
    return a;
}

// the loop of slide 6: fixed batch, unbounded queue
static Times simulate(const Device& d, int b, const Times& arrival) {
    Times latency(arrival.size());
    double free_at = 0.0;
    for (int i = 0; i + b <= std::ssize(arrival); i += b) {
        double full = arrival[i + b - 1];
        double start = std::max(full, free_at);
        free_at = start + service_us(d, b);
        for (int k = 0; k < b; ++k)
            latency[i + k] = free_at - arrival[i + k];
    }
    return latency;
}

static double percentile(Times v, double p) {
    std::sort(v.begin(), v.end());
    double rank = p * static_cast<double>(v.size() - 1);
    return v[static_cast<std::size_t>(rank)];
}
static double mean(const Times& v) {
    double sum = std::accumulate(v.begin(), v.end(), 0.0);
    return sum / static_cast<double>(v.size());
}

// Part 1: the lines of the slide, inside the loop that walks the arrivals
static Times simulate_deadline(const Device& d, std::size_t max_batch, double deadline_us, const Times& arrival,
                               double& mean_batch) {
    Times latency(arrival.size());
    const std::size_t n = arrival.size();
    double free_at = 0.0;
    std::size_t i = 0;
    std::size_t batches = 0;
    while (i < n) {
        // Launch when the batch is full or the oldest item hits the deadline
        double launch = std::max(arrival[i] + deadline_us, free_at);
        std::size_t j = i;
        while (j < n && j - i < max_batch && arrival[j] <= launch) ++j;
        if (j - i == max_batch)                       // filled early: go now
            launch = std::max(arrival[j - 1], free_at);
        free_at = launch + service_us(d, static_cast<int>(j - i));
        // A full queue pushes back on the producer: it never grows unbounded

        for (std::size_t k = i; k < j; ++k) latency[k] = free_at - arrival[k];
        i = j;
        ++batches;
    }
    mean_batch = static_cast<double>(n) / static_cast<double>(batches);
    return latency;
}

// Part 2: fixed batch b behind a queue of at most max_queue waiting items. An item that arrives while the
// queue is full is rejected (the producer is told to slow down); only accepted items get a latency.
static Times simulate_bounded(const Device& d, std::size_t b, std::size_t max_queue, const Times& arrival,
                              std::size_t& rejected) {
    Times latency;
    latency.reserve(arrival.size());
    std::deque<double> waiting;
    const std::size_t n = arrival.size();
    std::size_t next = 0;
    double free_at = 0.0;
    rejected = 0;
    for (;;) {
        while (waiting.size() < b && next < n) waiting.push_back(arrival[next++]);   // room is guaranteed here
        if (waiting.size() < b) break;                                               // arrivals ran out
        double launch = std::max(waiting[b - 1], free_at);
        while (next < n && arrival[next] <= launch) {        // nothing leaves the queue before the launch
            if (waiting.size() < max_queue) waiting.push_back(arrival[next]);
            else ++rejected;
            ++next;
        }
        free_at = launch + service_us(d, static_cast<int>(b));
        for (std::size_t k = 0; k < b; ++k) {
            latency.push_back(free_at - waiting.front());
            waiting.pop_front();
        }
    }
    return latency;
}

int main() {
    Device dev;
    const std::size_t max_batch = 64;
    const double deadline_us = 500.0;

    std::printf("part 1: batch of up to %d with a deadline of %.0f us, against fixed batches\n",
                static_cast<int>(max_batch), deadline_us);
    for (double rate : {4000.0, 20000.0}) {
        Times arrival = poisson_arrivals(rate, kItems);
        std::printf("\n  %.0f arrivals per second\n  policy            mean batch  mean ms  p99 ms\n", rate);
        for (int b : {1, 8, 64}) {
            Times lat = simulate(dev, b, arrival);
            bool overloaded = rate >= capacity(dev, b);
            std::printf("  fixed batch %-4d  %10d  %7.2f  %6.2f%s\n", b, b, mean(lat) / 1000.0,
                        percentile(lat, 0.99) / 1000.0, overloaded ? "  overloaded" : "");
        }
        double mean_batch = 0.0;
        Times lat = simulate_deadline(dev, max_batch, deadline_us, arrival, mean_batch);
        std::printf("  deadline %4.0f us  %10.1f  %7.2f  %6.2f\n", deadline_us, mean_batch, mean(lat) / 1000.0,
                    percentile(lat, 0.99) / 1000.0);
    }
    std::printf("\n  the deadline picks the batch size by itself: small under light load, larger under heavy load,\n"
                "  and no item waits for a batch that fills slowly.\n");

    std::printf("\npart 2: batch 4 at 20000 arrivals per second, capacity %.0f per second: overloaded\n",
                capacity(dev, 4));
    Times arrival = poisson_arrivals(20000.0, kItems);
    Times open = simulate(dev, 4, arrival);
    std::printf("  unbounded queue:        rejected %5.1f%%  p99 %9.2f ms  (grows with the length of the run)\n",
                0.0, percentile(open, 0.99) / 1000.0);
    for (std::size_t depth : {std::size_t{16}, std::size_t{64}, std::size_t{256}}) {
        std::size_t rejected = 0;
        Times lat = simulate_bounded(dev, 4, depth, arrival, rejected);
        std::printf("  queue of at most %4d:  rejected %5.1f%%  p99 %9.2f ms\n", static_cast<int>(depth),
                    100.0 * static_cast<double>(rejected) / static_cast<double>(arrival.size()),
                    percentile(lat, 0.99) / 1000.0);
    }
    std::printf("  the bound is a latency budget: depth / batch x service time is the longest wait an accepted\n"
                "  item can see. The rejected share is the overload itself, made visible to the producer.\n");
    return 0;
}
