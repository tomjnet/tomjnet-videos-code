// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 8: sweep the batch size from 1 to 64
// Build: make 08_sweep
//
// A model, not a measurement: no device is touched, the latencies come out of the loop of slide 6.
// Every parameter is here on top: edit, build and read your own table.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <numeric>
#include <random>
#include <vector>

using Times = std::vector<double>;   // microseconds

struct Device {
    double fixed_us = 200.0;    // launch plus PCIe crossings, per batch
    double per_item_us = 10.0;  // compute, per item
};
static const double kSecondRate = 20000.0;   // arrivals per second of the second sweep
static const int kItems = 200000;            // a multiple of 64, so every batch size uses every item
static const unsigned kSeed = 8;             // fixed: two runs and two toolchains do the same work

static double service_us(const Device& d, int batch) { return d.fixed_us + d.per_item_us * batch; }
static double capacity(const Device& d, int batch) { return batch * 1e6 / service_us(d, batch); }

// random gaps around a fixed average rate; our own exponential instead of std::exponential_distribution,
// whose output is allowed to differ between standard libraries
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

// the two functions of slide 7
static double percentile(Times v, double p) {
    std::sort(v.begin(), v.end());
    double rank = p * static_cast<double>(v.size() - 1);
    return v[static_cast<std::size_t>(rank)];
}
static double mean(const Times& v) {
    double sum = std::accumulate(v.begin(), v.end(), 0.0);
    return sum / static_cast<double>(v.size());
}

// the same sweep as main(), for another arrival rate, with the best row marked
static void sweep_again(const Device& dev, double rate) {
    Times arrival = poisson_arrivals(rate, kItems);
    std::printf("batch  capacity/s  util  mean ms  p99 ms\n");
    int best = 0;
    double best_p99 = 0.0;
    for (int b = 1; b <= 64; b *= 2) {
        Times lat = simulate(dev, b, arrival);
        double util = rate / capacity(dev, b);
        double p99 = percentile(lat, 0.99) / 1000.0;
        std::printf("%5d  %10.0f  %4.2f  %7.2f  %6.2f%s\n", b, capacity(dev, b), util, mean(lat) / 1000.0, p99,
                    util >= 1.0 ? "  overloaded: grows with the length of the run" : "");
        if (util < 1.0 && (best == 0 || p99 < best_p99)) {
            best = b;
            best_p99 = p99;
        }
    }
    std::printf("best p99 at %.0f arrivals per second: batch %d with %.2f ms\n", rate, best, best_p99);
}

int main() {
    Device dev;                          // 200 us fixed, 10 us per item
    const double rate = 4000.0;          // arrivals per second, random gaps
    Times arrival = poisson_arrivals(rate, 200000);
    std::printf("batch  capacity/s  util  mean ms  p99 ms\n");
    for (int b = 1; b <= 64; b *= 2) {
        Times lat = simulate(dev, b, arrival);
        double util = rate / capacity(dev, b);  // above 1: never catches up
        std::printf("%5d  %10.0f  %4.2f  %7.2f  %6.2f\n", b,
                    capacity(dev, b), util, mean(lat) / 1000.0,
                    percentile(lat, 0.99) / 1000.0);
    }
    std::printf("capacity climbs with every doubling; the p99 falls once (batch 1 sits at 84 percent\n"
                "utilization, on the hockey stick) and then climbs, because the batch fills slowly.\n\n");

    std::printf("the same sweep at %.0f arrivals per second:\n", kSecondRate);
    sweep_again(dev, kSecondRate);
    std::printf("the sweet spot moved: the right batch size depends on the load, not on the datasheet.\n");
    return 0;
}
