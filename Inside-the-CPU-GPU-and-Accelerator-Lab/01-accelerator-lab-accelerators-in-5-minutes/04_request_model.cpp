// Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 4: one request as a c++ model
// Build: make 04_request_model
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <cstdio>
#include <cstring>

int main() {
    // One offloaded request as data: five stages, three kinds of cost.
    struct Stage { const char* name; const char* cost; double us; };

    const Stage request[] = {
        {"host prepare", "orchestration",  20.0},  // CPU fills the buffer
        {"copy in",      "data movement", 400.0},  // PCIe crossing 1
        {"launch",       "orchestration",  10.0},  // queue the work
        {"compute",      "compute",       150.0},  // the device works
        {"copy out",     "data movement", 400.0},  // PCIe crossing 2
    };
    // typical microseconds for about 8 MB each way: edit and rerun
    const double cpu_only_us = 3000.0;             // same work, no offload

    std::printf("one offloaded request (typical values, not measured)\n\n");
    std::printf("  %-13s %-14s %8s\n", "stage", "kind of cost", "us");
    for (const Stage& s : request)
        std::printf("  %-13s %-14s %8.0f\n", s.name, s.cost, s.us);

    // the three costs of every offload: add the stages of each kind
    const char* kinds[] = {"compute", "data movement", "orchestration"};
    double total = 0.0;
    for (const Stage& s : request) total += s.us;
    std::printf("\n  %-14s %8s %7s\n", "kind of cost", "us", "share");
    for (const char* kind : kinds) {
        double sum = 0.0;
        for (const Stage& s : request)
            if (std::strcmp(s.cost, kind) == 0) sum += s.us;
        std::printf("  %-14s %8.0f %6.1f%%\n", kind, sum, 100.0 * sum / total);
    }
    std::printf("  %-14s %8.0f\n", "total", total);
    std::printf("\nthe same work on the CPU alone: %.0f us\n", cpu_only_us);
    std::printf("the device only speeds up the compute row; the other two rows are the price of asking for help\n");
    return 0;
}
