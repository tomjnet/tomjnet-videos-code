// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 5: initiation interval
// Build: make 05_latency_model
#include <iomanip>
#include <iostream>

// Latency: depth times the clock period. The same for every item.
// Throughput: one item every II clocks once the pipeline is full.
struct Pipeline { int depth; double period_ns; int ii; };
double latency_ns(const Pipeline& p) { return p.depth * p.period_ns; }
double items_per_sec(const Pipeline& p) {
    return 1e9 / (p.ii * p.period_ns);
}

static void report(const char* name, const Pipeline& p) {
    std::cout << std::left << std::setw(9) << name << std::right
              << std::setw(6) << p.depth
              << std::setw(10) << p.period_ns
              << std::setw(9) << 1000.0 / p.period_ns
              << std::setw(5) << p.ii
              << std::setw(12) << latency_ns(p)
              << std::setw(14) << items_per_sec(p) / 1e6 << '\n';
}

int main() {
    Pipeline shallow{4, 4.0, 1};  // 250 MHz: 16 ns, 250 M items per sec
    // 8 shorter stages at 500 MHz (2 ns): the same 16 ns, twice the rate
    Pipeline deep{8, 2.0, 1};
    // II = 2, a stage that needs two clocks: half the throughput
    Pipeline slow{4, 4.0, 2};

    std::cout << "a model with typical clock rates, not a measurement\n\n";
    std::cout << std::fixed << std::setprecision(1);
    std::cout << "pipeline  depth  period ns    MHz   II  latency ns  M items / s\n";
    report("shallow", shallow);
    report("deep", deep);
    report("slow", slow);

    // How long until N items are done: the fill (depth clocks) plus II clocks for every further item.
    const long long n = 1000000;
    std::cout << "\nclocks to finish " << n << " items: fill + (n - 1) x II\n";
    const char* names[3] = {"shallow", "deep", "slow"};
    const Pipeline all[3] = {shallow, deep, slow};
    for (int i = 0; i < 3; ++i) {
        const Pipeline& p = all[i];
        long long clocks = p.depth + (n - 1) * p.ii;
        std::cout << "  " << std::left << std::setw(9) << names[i] << std::right << std::setw(9) << clocks << " clocks = "
                  << std::setw(7) << static_cast<double>(clocks) * p.period_ns / 1e6 << " ms"
                  << "   (the fill is " << p.depth << " clocks of them)\n";
    }
    std::cout << "\nlatency depends on depth x period, throughput on II x period: two separate knobs\n";
    return 0;
}
