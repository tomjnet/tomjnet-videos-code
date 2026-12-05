// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 11: benchmark plan: measure end to end
// Build: make 11_latency_budget
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <random>
#include <vector>

// End to end budget: every stage counts, not only the device.
struct Stage { const char* name; double p50_us; double p99_us; };
constexpr std::array<Stage, 5> kPath{{
    {"wire to device",    0.5,  0.6},   // typical, not measured
    {"decode on device",  0.8,  0.9},
    {"DMA to host ring",  2.0,  4.0},   // one PCIe crossing
    {"strategy thread",   6.0, 25.0},   // the host owns the tail
    {"order to wire",     3.0,  9.0}}};

constexpr double kBudgetUs = 50.0;      // the p99 budget of slide 3, wire to order
constexpr int kMessages = 200000;       // one replayed burst

// A model of one stage: 98 of 100 messages land near the median, 2 of 100 land around the p99, so the
// 99th percentile of the stage is its p99_us.
// Fixed seed and plain arithmetic on the raw generator, so every toolchain replays the same burst.
static double draw(const Stage& s, std::mt19937& rng) {
    const double u = static_cast<double>(rng()) / 4294967296.0;      // [0, 1)
    const double v = static_cast<double>(rng()) / 4294967296.0;
    if (u < 0.98) return s.p50_us * (0.9 + 0.2 * v);                 // the body: median plus or minus 10 percent
    return s.p99_us * (0.75 + 0.5 * v);                              // the tail: 0.75 to 1.25 times the p99
}

static double percentile(std::vector<double>& v, double p) {
    std::sort(v.begin(), v.end());
    const std::size_t i = static_cast<std::size_t>(p * static_cast<double>(v.size() - 1));
    return v[i];
}

int main() {
    // 1. The budget on paper: add the stages.
    double sum50 = 0.0, sum99 = 0.0;
    std::printf("%-18s %9s %9s %12s\n", "stage (typical)", "p50 us", "p99 us", "share of p99");
    for (const Stage& s : kPath) { sum50 += s.p50_us; sum99 += s.p99_us; }
    for (const Stage& s : kPath) {
        std::printf("%-18s %9.1f %9.1f %11.0f%%\n", s.name, s.p50_us, s.p99_us, 100.0 * s.p99_us / sum99);
    }
    std::printf("%-18s %9.1f %9.1f   budget %.0f us\n", "sum", sum50, sum99, kBudgetUs);
    std::printf("the two device stages are %.0f%% of the summed p99: a device only benchmark misses the rest.\n",
                100.0 * (kPath[0].p99_us + kPath[1].p99_us) / sum99);

    // 2. Percentiles do not add. Replay a burst through the model and read the real end to end p99.
    std::mt19937 rng(20260917u);
    std::vector<double> total(static_cast<std::size_t>(kMessages), 0.0);
    std::array<std::vector<double>, kPath.size()> per_stage;
    for (std::size_t s = 0; s < kPath.size(); ++s) {
        per_stage[s].reserve(static_cast<std::size_t>(kMessages));
        for (std::size_t m = 0; m < total.size(); ++m) {
            const double t = draw(kPath[s], rng);
            per_stage[s].push_back(t);
            total[m] += t;                                           // stages are independent in this model
        }
    }
    double model_sum99 = 0.0;
    for (std::size_t s = 0; s < kPath.size(); ++s) model_sum99 += percentile(per_stage[s], 0.99);
    std::vector<double> sorted = total;
    const double e2e50 = percentile(sorted, 0.50);
    const double e2e99 = percentile(sorted, 0.99);
    const double e2e999 = percentile(sorted, 0.999);

    std::printf("\nmodel replay of %d messages (a simulation, not a measurement)\n", kMessages);
    std::printf("  sum of the per stage p99   %7.1f us   a pessimistic bound\n", model_sum99);
    std::printf("  end to end median          %7.1f us\n", e2e50);
    std::printf("  end to end p99             %7.1f us   the number the plan reports\n", e2e99);
    std::printf("  end to end p99.9           %7.1f us   the deep tail of the burst\n", e2e999);
    std::printf("  budget                     %7.1f us   p99 %s, p99.9 %s\n", kBudgetUs,
                e2e99 <= kBudgetUs ? "inside" : "OUTSIDE", e2e999 <= kBudgetUs ? "inside" : "OUTSIDE");
    std::printf("all stages rarely hit their tail on the same message, so the real p99 sits under the sum:\n");
    std::printf("timestamp every message at the wire and at the order, and take the percentile of the difference.\n");

    // 3. The plan itself.
    std::printf("\nbenchmark plan\n");
    std::printf("  1. measure wire to order with hardware timestamps, plus t0 to t3 per stage\n");
    std::printf("  2. replay a recorded burst at the peak rate, not a steady load\n");
    std::printf("  3. report median, p99 and p99.9, never the mean\n");
    std::printf("  4. run the same harness on the runner up: that is the baseline\n");
    std::printf("  5. take the timings on real Linux hardware, not in a virtual machine\n");
    return 0;
}
