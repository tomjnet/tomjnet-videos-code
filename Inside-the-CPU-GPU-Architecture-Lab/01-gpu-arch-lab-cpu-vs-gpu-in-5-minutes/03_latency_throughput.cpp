// CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 3: more cores are not a faster cpu
// Build: make 03_latency_throughput
#include <cstdio>

struct Processor {
    const char* name;
    double step_ns;   // one unit works on one item
    long   units;     // items in flight at the same time
    double trip_ns;   // fixed cost to reach it: copy plus launch
};
double finish_ns(const Processor& p, long items) {
    long waves = (items + p.units - 1) / p.units;   // rounds up
    return p.trip_ns + static_cast<double>(waves) * p.step_ns;
}
const Processor cpu{"CPU", 1.0, 8, 0.0};           // few, fast
const Processor gpu{"GPU", 4.0, 4096, 20000.0};    // many, slower

// Every number above is a parameter of the model, not a measurement: change them and run again.
static void print_processor(const Processor& p) {
    std::printf("  %-4s step %4.1f ns   units %5ld   trip %8.1f ns\n", p.name, p.step_ns, p.units, p.trip_ns);
}

int main() {
    std::printf("the model: finish = trip + waves * step, waves = items / units rounded up\n");
    print_processor(cpu);
    print_processor(gpu);

    // Latency is the first row (one item); throughput is what decides the last rows.
    const long sizes[] = {1, 64, 4096, 160000, 1000000, 2073600};
    std::printf("\n%10s %14s %14s   %s\n", "items", "CPU finish ns", "GPU finish ns", "first to finish");
    for (long items : sizes) {
        double c = finish_ns(cpu, items);
        double g = finish_ns(gpu, items);
        std::printf("%10ld %14.1f %14.1f   %s\n", items, c, g, c <= g ? cpu.name : gpu.name);
    }

    // The break even size: the smallest item count where the GPU of the model finishes first.
    long break_even = 1;
    while (finish_ns(cpu, break_even) <= finish_ns(gpu, break_even)) break_even += cpu.units;
    std::printf("\nbreak even of this model: about %ld items\n", break_even);

    // More units do not help one thread: give the GPU ten times the units and ask for one item again.
    const Processor wider{"GPU10", gpu.step_ns, gpu.units * 10, gpu.trip_ns};
    std::printf("one item on %ld units: %.1f ns, on %ld units: %.1f ns (no change: latency is step plus trip)\n",
                gpu.units, finish_ns(gpu, 1), wider.units, finish_ns(wider, 1));
    std::printf("throughput at 2073600 items: CPU %.0f, GPU %.0f items per microsecond (model)\n",
                2073600.0 / finish_ns(cpu, 2073600) * 1000.0, 2073600.0 / finish_ns(gpu, 2073600) * 1000.0);
    return 0;
}
