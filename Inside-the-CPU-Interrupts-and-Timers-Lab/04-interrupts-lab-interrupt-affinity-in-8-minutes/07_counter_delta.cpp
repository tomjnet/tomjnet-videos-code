// Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 7: which cpu counter moved?
// Build: make 07_counter_delta
// Usage: ./07_counter_delta [irq]      irq is the row label of /proc/interrupts: 27, LOC, RES ...
//
// /proc/interrupts is plain text behind std::ifstream, so there is no Linux only call to guard. Where the
// file does not exist the program says so and runs the same code over two typical snapshots.
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <istream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using Row = std::pair<std::string, std::vector<long long>>;   // row label, one counter per CPU

// Header line "CPU0 CPU1 ..." gives the column count; every row is "label: n n n n description".
static std::vector<Row> parse_interrupts(std::istream& in) {
    std::vector<Row> rows;
    std::string line;
    if (!std::getline(in, line)) return rows;
    std::istringstream header(line);
    std::size_t cpus = 0;
    for (std::string word; header >> word;) ++cpus;
    while (std::getline(in, line)) {
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        const std::size_t start = line.find_first_not_of(' ');
        Row row{line.substr(start, colon - start), {}};
        std::istringstream rest(line.substr(colon + 1));
        for (std::string word; row.second.size() < cpus && rest >> word;) {
            if (word.find_first_not_of("0123456789") != std::string::npos) break;   // the description began
            row.second.push_back(std::stoll(word));
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

// Two typical snapshots, one second apart, after IRQ 27 was moved to CPU 2.
static const char* typical[2] = {
    "           CPU0       CPU1       CPU2       CPU3\n"
    "  1:         9          0          0          0   IO-APIC   1-edge      i8042\n"
    " 27:     90210          0       1200          0   PCI-MSI 524288-edge   eth0-rx-0\n"
    " 45:      3100          0          0          0   PCI-MSI 1048577-edge  nvme0q1\n"
    "LOC:    501200     498800     120400     119900   Local timer interrupts\n",
    "           CPU0       CPU1       CPU2       CPU3\n"
    "  1:         9          0          0          0   IO-APIC   1-edge      i8042\n"
    " 27:     90210          0       2050          0   PCI-MSI 524288-edge   eth0-rx-0\n"
    " 45:      3140          0          0          0   PCI-MSI 1048577-edge  nvme0q1\n"
    "LOC:    501450     499050     120650     120150   Local timer interrupts\n"};

static bool g_real = false;   // true when /proc/interrupts could be read
static int g_reads = 0;       // which typical snapshot comes next

static std::vector<Row> read_table() {
    std::ifstream file("/proc/interrupts");
    if (file) {
        g_real = true;
        return parse_interrupts(file);
    }
    std::istringstream text(typical[g_reads++ % 2]);
    return parse_interrupts(text);
}

static std::vector<long long> counts_of(const std::string& irq) {
    for (Row& row : read_table())
        if (row.first == irq) return std::move(row.second);
    return {};
}

static long long total(const std::vector<long long>& counts) {
    long long sum = 0;
    for (long long c : counts) sum += c;
    return sum;
}

int main(int argc, char** argv) {
    const std::vector<Row> warm = read_table();   // warm up read: the first read of a /proc file can itself
    g_reads = 0;                                  // cause a little activity, so no baseline comes from it
    if (!g_real)
        std::cout << "this sample needs Linux: it would read /proc/interrupts twice and name the CPUs whose\n"
                     "counter grew. Same code over two typical snapshots (IRQ 27 already moved to CPU 2):\n";

    std::string irq = argc > 1 ? argv[1] : "";
    if (irq.empty()) {                            // no argument: take the row that changes the most
        const std::vector<Row> a = read_table();
        if (g_real) std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const std::vector<Row> b = read_table();
        g_reads = 0;
        long long best_device = 0;                // device rows have a number as label: prefer them
        long long best_any = 0;
        std::string any_row;
        for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
            if (a[i].first != b[i].first) continue;
            const bool device_row = a[i].first.find_first_not_of("0123456789") == std::string::npos;
            const long long grew = total(b[i].second) - total(a[i].second);
            if (device_row && grew > best_device) { best_device = grew; irq = a[i].first; }
            if (grew > best_any) { best_any = grew; any_row = a[i].first; }
        }
        if (irq.empty()) irq = any_row;           // WSL: often only LOC, RES or a Hyper-V row moves
        if (irq.empty() && !a.empty()) irq = a.front().first;
    }
    if (irq.empty() || counts_of(irq).empty()) {
        std::cout << "no row named '" << irq << "' with per CPU counters in /proc/interrupts ("
                  << warm.size() << " rows read)\n";
        return 0;
    }
    g_reads = 0;
    std::cout << "watching row " << irq << " for one second\n";

    // /proc/interrupts: one row per IRQ, one column per CPU
    // cost: two reads of one small file, one second apart
    std::vector<long long> before = counts_of(irq);      // irq = "27"
    std::this_thread::sleep_for(std::chrono::seconds(1));
    std::vector<long long> after = counts_of(irq);
    before.resize(after.size(), 0);                      // a CPU that came online in between
    bool any = false;
    for (std::size_t cpu = 0; cpu < after.size(); ++cpu) {
        long long delta = after[cpu] - before[cpu];
        if (delta > 0)                      // this CPU took the IRQ
            std::cout << "CPU" << cpu << "  +" << delta
                      << " interrupts per second\n";
        any = any || delta > 0;
    }

    if (!any) std::cout << "no CPU counter grew: a quiet IRQ, make it fire (ping, disk read) and run again\n";
    std::cout << "move the IRQ with 06_move_irq.sh, run this again: another CPU is named, the old one is gone\n";
    return 0;
}
