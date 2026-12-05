// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 6: the simulation: one loop, two waits
// Build: make 06_simulate
//
// A model, not a measurement: arrival times go in, one latency per item comes out. No threads, no device,
// no timers. Regular arrivals here, so each of the two waits can be seen alone; 08_sweep uses random gaps.
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <vector>

using Times = std::vector<double>;   // microseconds

struct Device {
    double fixed_us = 200.0;    // launch plus PCIe crossings, per batch
    double per_item_us = 10.0;  // compute, per item
};
double service_us(const Device& d, int batch) {
    return d.fixed_us + d.per_item_us * batch;
}

Times simulate(const Device& d, int b, const Times& arrival) {
    Times latency(arrival.size());
    double free_at = 0.0;                        // device busy until
    for (int i = 0; i + b <= std::ssize(arrival); i += b) {
        double full = arrival[i + b - 1];        // wait 1: batch fills
        double start = std::max(full, free_at);  // wait 2: busy device
        free_at = start + service_us(d, b);      // the whole batch runs
        for (int k = 0; k < b; ++k)              // all finish together
            latency[i + k] = free_at - arrival[i + k];
    }
    return latency;                              // microseconds each
}

// regular arrivals, one every gap_us: the picture of slide 4
static Times regular_arrivals(double gap_us, int count) {
    Times a;
    a.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) a.push_back(gap_us * i);
    return a;
}

static void show(const char* title, const Times& arrival, const Times& latency, int count) {
    std::printf("%s\n  item  arrives us  latency us\n", title);
    for (int i = 0; i < count; ++i)
        std::printf("  %4d  %10.0f  %10.0f\n", i + 1, arrival[static_cast<std::size_t>(i)],
                    latency[static_cast<std::size_t>(i)]);
}

int main() {
    Device dev;

    // slide 4: batch of 8, one arrival every 250 us. Item 1 waits 1750 us to fill, then 280 us of service.
    Times slow = regular_arrivals(250.0, 16);
    show("batch of 8, one arrival every 250 us (wait 1 dominates: the batch fills slowly)",
         slow, simulate(dev, 8, slow), 8);

    // the same arrivals with a batch of 1: every item pays 210 us and the device idles in between
    show("\nbatch of 1, same arrivals (no wait at all: 200 us fixed + 10 us)", slow, simulate(dev, 1, slow), 4);

    // arrivals faster than batch 1 can serve (one every 100 us against 210 us of service): wait 2 grows
    Times fast = regular_arrivals(100.0, 16);
    show("\nbatch of 1, one arrival every 100 us (wait 2 dominates: busy device, the queue grows)",
         fast, simulate(dev, 1, fast), 8);

    // the batch of 8 absorbs that rate: 280 us of service for every 800 us of arrivals
    show("\nbatch of 8, one arrival every 100 us (the batch keeps up)", fast, simulate(dev, 8, fast), 8);
    return 0;
}
