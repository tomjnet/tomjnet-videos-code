// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 7: p99, not the mean
// Build: make 07_percentile
//
// A model, not a measurement. Two data sets: the 99 plus 1 example of the slide, then the latencies of the
// batch simulation (batch of 1 at 4000 arrivals per second), where the queue builds a real tail.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <numeric>
#include <random>
#include <vector>

using Times = std::vector<double>;   // microseconds

// p99: 99 of every 100 items finish at or under this latency
double percentile(Times v, double p) {       // by value: sorts a copy
    std::sort(v.begin(), v.end());
    double rank = p * static_cast<double>(v.size() - 1);
    return v[static_cast<std::size_t>(rank)];
}
// The mean hides the tail: 99 items at 1 ms plus one at 100 ms
// average about 2 ms, a latency that no item ever saw
double mean(const Times& v) {
    double sum = std::accumulate(v.begin(), v.end(), 0.0);
    return sum / static_cast<double>(v.size());
}

struct Device {
    double fixed_us = 200.0;    // launch plus PCIe crossings, per batch
    double per_item_us = 10.0;  // compute, per item
};
static double service_us(const Device& d, int batch) { return d.fixed_us + d.per_item_us * batch; }

// random gaps around a fixed average rate; our own exponential, so every toolchain does the same work
static Times poisson_arrivals(double per_second, int count) {
    std::mt19937 rng(8);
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

// the loop of slide 6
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

static void report(const char* title, const Times& v) {
    std::printf("%s (%d items)\n", title, static_cast<int>(v.size()));
    std::printf("  mean   %9.1f us\n", mean(v));
    std::printf("  median %9.1f us\n", percentile(v, 0.50));
    std::printf("  p99    %9.1f us\n", percentile(v, 0.99));
    std::printf("  p99.9  %9.1f us\n", percentile(v, 0.999));
    std::printf("  max    %9.1f us\n", percentile(v, 1.0));
}

int main() {
    // the example of the slide: 99 items at 1 ms and one at 100 ms
    Times example(99, 1000.0);
    example.push_back(100000.0);
    report("99 items at 1 ms plus one at 100 ms", example);
    std::printf("  the mean, about 2 ms, is a latency no item saw; the median says 1 ms.\n"
                "  with 100 samples the outlier is the max and nothing else: p99.9 needs thousands of samples\n\n");

    // a real tail: batch of 1 at 84 percent utilization, 200000 items
    Device dev;
    Times lat = simulate(dev, 1, poisson_arrivals(4000.0, 200000));
    report("simulation, batch 1, 4000 arrivals per second", lat);
    std::printf("  an idle device answers in %.0f us; the queue pushes the p99 to %.1fx the median\n\n",
                service_us(dev, 1), percentile(lat, 0.99) / percentile(lat, 0.50));

    // fan out: a request that needs n calls is as slow as its slowest call
    std::printf("fan out: chance that a request with n calls meets at least one call above the p99\n");
    for (int n : {1, 10, 100})
        std::printf("  n = %3d: %5.1f%%\n", n, 100.0 * (1.0 - std::pow(0.99, n)));
    return 0;
}
