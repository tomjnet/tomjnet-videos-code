// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 3: batching buys throughput
// Build: make 03_batch_cost
//
// A model, not a measurement: no device is touched. The two numbers of Device are typical orders of
// magnitude (a launch plus two PCIe crossings, a small kernel per item). Edit them and run again.
#include <cstdio>

struct Device {
    double fixed_us = 200.0;    // launch plus PCIe crossings, per batch
    double per_item_us = 10.0;  // compute, per item
};
// One batch pays the fixed part once: that is the whole trick
double service_us(const Device& d, int batch) {
    return d.fixed_us + d.per_item_us * batch;
}
// Peak items per second: rises with every larger batch
double capacity(const Device& d, int batch) {
    return batch * 1e6 / service_us(d, batch);
}

int main() {
    Device dev;
    std::printf("device model: %.0f us fixed per batch, %.0f us per item\n\n", dev.fixed_us, dev.per_item_us);
    std::printf("batch  service us  us per item  fixed share  capacity items/s\n");
    for (int b = 1; b <= 64; b *= 2) {
        double svc = service_us(dev, b);
        std::printf("%5d  %10.0f  %11.1f  %10.0f%%  %16.0f\n", b, svc, svc / b, 100.0 * dev.fixed_us / svc,
                    capacity(dev, b));
    }
    std::printf("\nbatch 64 against batch 1: %.1fx the capacity, from the same device\n",
                capacity(dev, 64) / capacity(dev, 1));
    std::printf("the limit is 1e6 / per_item_us = %.0f items/s: there the fixed cost is fully amortized\n",
                1e6 / dev.per_item_us);
    std::printf("this table says nothing about how long one item waits: see 06_simulate\n");
    return 0;
}
