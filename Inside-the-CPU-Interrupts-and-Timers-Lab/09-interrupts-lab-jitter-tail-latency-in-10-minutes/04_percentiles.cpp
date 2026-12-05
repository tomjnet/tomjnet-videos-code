// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 4: percentiles from samples
// Build: make 04_percentiles
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <vector>

// nearest rank on sorted samples: O(1) per percentile after one sort
double percentile(const std::vector<double>& sorted, double p) {
    auto n = static_cast<double>(sorted.size());
    auto rank = static_cast<std::size_t>(std::ceil(p / 100.0 * n));
    return sorted[rank == 0 ? 0 : rank - 1];
}

// a run of n samples in microseconds: `slow` of them took 1000 us, the rest 5 us
static std::vector<double> make_run(std::size_t n, std::size_t slow) {
    std::vector<double> v(n, 5.0);
    for (std::size_t i = 0; i < slow; ++i) v[(i * 37 + 11) % n] = 1000.0;   // scattered, not sorted
    return v;
}

int main() {
    std::vector<double> us = make_run(1000, 10);   // the example of the slide: 990 at 5 us, 10 at 1000 us
    double mean = std::accumulate(us.begin(), us.end(), 0.0) / static_cast<double>(us.size());

    std::sort(us.begin(), us.end());             // O(n log n), once
    double p50    = percentile(us, 50.0);        // the typical case
    double p99    = percentile(us, 99.0);        // 1 in 100 is slower
    double p999   = percentile(us, 99.9);        // 1 in 1000: the tail
    double jitter = us.back() - us.front();      // max minus min

    std::cout << "1000 samples: 990 at 5 us, 10 at 1000 us\n";
    std::cout << "  average " << mean << " us   (no sample ever took this long, or this short)\n";
    std::cout << "  p50     " << p50 << " us\n";
    std::cout << "  p99     " << p99 << " us   (990 samples are at or under it)\n";
    std::cout << "  p99.9   " << p999 << " us   (decided by very few points: take more samples)\n";
    std::cout << "  max     " << us.back() << " us,  jitter (max - min) " << jitter << " us\n";

    // percentiles do not average: merge the samples and compute again
    std::vector<double> a = make_run(1000, 0);    // a quiet run
    std::vector<double> b = make_run(1000, 30);   // a run with 3 percent slow samples
    std::vector<double> both = a;
    both.insert(both.end(), b.begin(), b.end());
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    std::sort(both.begin(), both.end());
    double pa = percentile(a, 99.0);
    double pb = percentile(b, 99.0);
    double merged = percentile(both, 99.0);
    std::cout << "\ntwo runs: p99 of A = " << pa << " us, p99 of B = " << pb << " us\n";
    std::cout << "  mean of the two p99 values: " << (pa + pb) / 2.0 << " us   (wrong)\n";
    std::cout << "  p99 of the merged samples : " << merged << " us   (right)\n";

    bool ok = p50 == 5.0 && p99 == 5.0 && p999 == 1000.0 && merged == 1000.0;
    std::cout << (ok ? "\ncheck: PASS\n" : "\ncheck: FAIL\n");
    return ok ? 0 : 1;
}
