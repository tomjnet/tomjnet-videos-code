// Timer Interrupts and the Kernel Tick in 7 Minutes - slide 6: read the loc row twice
// Build: make 06_loc_rate
//
// Reads the local timer row of /proc/interrupts twice, one second apart, and prints timer interrupts per
// second for every logical CPU. No root needed. Without /proc/interrupts (Windows, macOS) it says so and exits 0.
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// /proc/interrupts: one row per source, one column per logical CPU
static std::vector<long long> read_row(const std::string& tag) {
    std::ifstream f("/proc/interrupts");
    std::vector<long long> v;
    for (std::string line, t; std::getline(f, line);) {
        std::istringstream in(line);
        if (!(in >> t) || t != tag) continue;
        for (long long n; in >> n;) v.push_back(n);  // one per CPU
    }
    return v;                // "LOC:" local timer, "HVS:" on Hyper-V
}

static std::vector<long long> delta(const std::vector<long long>& after, const std::vector<long long>& before) {
    std::vector<long long> d;
    for (std::size_t i = 0; i < after.size() && i < before.size(); ++i) d.push_back(after[i] - before[i]);
    return d;
}

static long long total(const std::vector<long long>& v) {
    long long sum = 0;
    for (long long n : v) sum += n;
    return sum;
}

// Two reads one second apart: the difference is the rate.
static std::vector<long long> rate_per_second(const std::string& tag) {
    const std::vector<long long> warm = read_row(tag);  // warm up read: the first open may fault in pages
    const std::vector<long long> before = read_row(tag);
    std::this_thread::sleep_for(std::chrono::seconds(1));
    std::vector<long long> rate = delta(read_row(tag), before);
    rate.resize(warm.size(), 0);
    return rate;
}

static void print_rates(const std::string& tag, const std::vector<long long>& rate) {
    std::cout << "row " << tag << " timer interrupts per second, this machine\n";
    for (std::size_t cpu = 0; cpu < rate.size(); ++cpu) {
        std::cout << "  CPU" << cpu << ": " << rate[cpu] << '\n';
    }
    std::cout << "  all CPUs: " << total(rate) << '\n';
}

int main() {
    if (read_row("LOC:").empty()) {
        std::cout << "this sample needs Linux: it would print local timer interrupts per second per CPU\n"
                  << "from the LOC row of /proc/interrupts (about CONFIG_HZ on a busy core, a handful on an\n"
                  << "idle tickless core).\n";
        return 0;
    }

    const std::vector<long long> loc = rate_per_second("LOC:");
    print_rates("LOC:", loc);

    if (total(loc) == 0) {
        std::cout << "\nLOC stands still: this kernel does not take its timer from the local APIC.\n";
        if (!read_row("HVS:").empty()) {
            std::cout << "This is a Hyper-V guest (WSL is one): the timer arrives on the HVS row instead.\n\n";
            print_rates("HVS:", rate_per_second("HVS:"));
        }
        std::cout << "\nTake real numbers on real Linux hardware.\n";
    } else {
        std::cout << "\nLOC counts every local timer interrupt: ticks plus expired hrtimers.\n"
                  << "Compare with the CONFIG_HZ line that 05_tick_config.sh prints.\n";
    }
    return 0;
}
