// Timer Interrupts and the Kernel Tick in 7 Minutes - slide 7: idle against a spinning thread
// Build: make 07_idle_vs_spin
//
// Samples the local timer row of /proc/interrupts across one idle second and across one second with a
// spinning thread, then prints both per CPU. Without /proc/interrupts (Windows, macOS) it says so and exits 0.
#include <atomic>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

static std::vector<long long> read_row(const std::string& tag) {
    std::ifstream f("/proc/interrupts");
    std::vector<long long> v;
    for (std::string line, t; std::getline(f, line);) {
        std::istringstream in(line);
        if (!(in >> t) || t != tag) continue;
        for (long long n; in >> n;) v.push_back(n);  // one per CPU
    }
    return v;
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

static void report(const std::string& tag, const std::vector<long long>& idle, const std::vector<long long>& busy) {
    std::cout << "row " << tag << " timer interrupts in one second, this machine\n";
    std::size_t hot = 0;
    for (std::size_t cpu = 0; cpu < idle.size() && cpu < busy.size(); ++cpu) {
        std::cout << "  CPU" << cpu << ": idle " << idle[cpu] << ", with the spinner " << busy[cpu] << '\n';
        if (busy[cpu] - idle[cpu] > busy[hot] - idle[hot]) hot = cpu;
    }
    std::cout << "  all CPUs: idle " << total(idle) << ", with the spinner " << total(busy) << '\n';
    if (!busy.empty() && !idle.empty()) {
        std::cout << "  biggest rise: CPU" << hot << " (+" << busy[hot] - idle[hot]
                  << "): the core that ran the spinner most of the second\n";
    }
}

// The same experiment for another row (the Hyper-V timer row of a WSL guest).
static void experiment(const std::string& tag) {
    auto before = read_row(tag);
    std::this_thread::sleep_for(1s);
    auto idle = delta(read_row(tag), before);
    std::atomic<bool> stop{false};
    std::thread spin([&] { while (!stop) {} });
    before = read_row(tag);
    std::this_thread::sleep_for(1s);
    auto busy = delta(read_row(tag), before);
    stop = true;
    spin.join();
    report(tag, idle, busy);
}

int main() {
    if (read_row("LOC:").empty()) {   // this first call is also the warm up read
        std::cout << "this sample needs Linux: it would print the LOC row of /proc/interrupts per CPU for an\n"
                  << "idle second and for a second with a spinning thread (the busy core climbs to about\n"
                  << "CONFIG_HZ, tickless idle cores stay near zero).\n";
        return 0;
    }

    // One idle second, then one second with a spinning thread
    auto before = read_row("LOC:");
    std::this_thread::sleep_for(1s);         // idle: NO_HZ stops the tick
    auto idle = delta(read_row("LOC:"), before);
    std::atomic<bool> stop{false};
    std::thread spin([&] { while (!stop) {} });   // one core at 100 percent
    before = read_row("LOC:");
    std::this_thread::sleep_for(1s);         // a busy core keeps its tick
    auto busy = delta(read_row("LOC:"), before);
    stop = true;
    spin.join();                             // compare idle[i] and busy[i]

    report("LOC:", idle, busy);

    if (total(idle) == 0 && total(busy) == 0) {
        std::cout << "\nLOC stands still: this kernel does not take its timer from the local APIC.\n";
        if (!read_row("HVS:").empty()) {
            std::cout << "This is a Hyper-V guest (WSL is one): the same experiment on the HVS row.\n\n";
            experiment("HVS:");
        }
        std::cout << "\nTake real numbers on real Linux hardware.\n";
    } else {
        std::cout << "\nThe thread is not pinned: if the rise is split across two cores, run it under\n"
                  << "taskset -c 2. On a core listed in nohz_full the busy count falls to about 1.\n";
    }
    return 0;
}
