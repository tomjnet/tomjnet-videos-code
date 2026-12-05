// Hardware Interrupts in 5 Minutes: From Device to Handler - slide 6: which irqs fired in the last second
// Build: make 06_changed_lines
// Reads /proc/interrupts twice, one second apart, and prints only the rows whose total changed.
// Without that file (Windows, macOS) the same parser runs on two built in texts, so the output still teaches.
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <istream>
#include <map>
#include <sstream>
#include <string>
#include <thread>

using Counts = std::map<std::string, std::uint64_t>;

static bool is_number(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

Counts snapshot() {                     // Counts: IRQ name -> total
    Counts total;                       // summed over every CPU
    std::ifstream in("/proc/interrupts");
    std::string line, irq, cell;
    std::getline(in, line);             // skip the CPU0 CPU1 header
    while (std::getline(in, line)) {
        std::istringstream row(line); row >> irq;   // "43:" or "LOC:"
        while (row >> cell && is_number(cell))      // stop at the text
            total[irq] += std::stoull(cell);
    }
    return total;                       // twice, 1 s apart: subtract
}

// the same loop over any stream: used for the built in texts when /proc/interrupts does not exist
static Counts snapshot_of(std::istream& in) {
    Counts total;
    std::string line, irq, cell;
    std::getline(in, line);
    while (std::getline(in, line)) {
        std::istringstream row(line); row >> irq;
        while (row >> cell && is_number(cell))
            total[irq] += std::stoull(cell);
    }
    return total;
}

static std::uint64_t grew(const Counts& before, const Counts& after, const std::string& irq) {
    auto a = after.find(irq);
    auto b = before.find(irq);
    std::uint64_t now = (a == after.end()) ? 0 : a->second;
    std::uint64_t was = (b == before.end()) ? 0 : b->second;
    return now > was ? now - was : 0;
}

static int print_changed(const Counts& before, const Counts& after, double seconds) {
    int changed = 0;
    for (const auto& entry : after) {
        std::uint64_t delta = grew(before, after, entry.first);
        if (delta == 0) continue;
        ++changed;
        std::cout << "  " << entry.first << " +" << delta << "  ("
                  << static_cast<std::uint64_t>(static_cast<double>(delta) / seconds) << " per second)\n";
    }
    return changed;
}

static const char* kBefore =
    "            CPU0     CPU1\n"
    "    1:          9        0  IO-APIC   1-edge       i8042\n"
    "   43:     120355        0  PCI-MSI 524288-edge    nvme0q1\n"
    "   57:       8812   301477  PCI-MSI 1048576-edge   eth0-rx-0\n"
    "  LOC:     914022   887310  Local timer interrupts\n";
static const char* kAfter =
    "            CPU0     CPU1\n"
    "    1:          9        0  IO-APIC   1-edge       i8042\n"
    "   43:     120355        0  PCI-MSI 524288-edge    nvme0q1\n"
    "   57:       8815   302901  PCI-MSI 1048576-edge   eth0-rx-0\n"
    "  LOC:     914272   887560  Local timer interrupts\n";

int main() {
    Counts warm = snapshot();            // first read: opens the file once and warms the allocator
    if (warm.empty()) {
        std::cout << "no /proc/interrupts here: parsing two built in texts, one second apart (typical lines)\n";
        std::istringstream a(kBefore);
        std::istringstream b(kAfter);
        Counts before = snapshot_of(a);
        Counts after = snapshot_of(b);
        int changed = print_changed(before, after, 1.0);
        std::cout << changed << " of " << after.size() << " rows changed: the NIC queue and the local timer\n";
        bool ok = changed == 2 && grew(before, after, "57:") == 1427 && grew(before, after, "LOC:") == 500;
        return ok ? 0 : 1;
    }

    Counts before = snapshot();
    auto t0 = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    Counts after = snapshot();
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    std::cout << "rows of /proc/interrupts that changed in " << seconds << " s on this machine:\n";
    int changed = print_changed(before, after, seconds);
    std::cout << changed << " of " << after.size() << " rows changed\n";
    std::cout << "LOC is the local timer; run ping or dd in another terminal and the device rows join the list\n";
    return 0;
}
