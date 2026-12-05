// Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 5: list every irq with its affinity
// Build: make 05_list_irq_affinity
//
// /proc/irq is plain text behind standard C++ (std::filesystem, std::ifstream), so this file has no
// Linux only call to guard: on a system without /proc/irq it says so, shows a typical listing and exits 0.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

// First line of a small text file, or "-" when the file is missing or unreadable
// (effective_affinity_list needs a recent kernel; WSL and virtual machines miss more).
static std::string first_line(const std::filesystem::path& file) {
    std::ifstream in(file);
    std::string line;
    if (!in || !std::getline(in, line) || line.empty()) return "-";
    return line;
}

int main() {
    std::error_code ec;
    if (!std::filesystem::is_directory("/proc/irq", ec)) {
        std::cout << "this sample needs Linux: it would list every IRQ of /proc/irq with its allowed\n"
                     "and effective CPU lists. Typical lines on a 4 CPU machine with one NIC and one NVMe:\n"
                     "IRQ 1  allowed 0-3  effective 0          (keyboard controller, legacy)\n"
                     "IRQ 27  allowed 0-3  effective 2         (eth0-rx-0, movable)\n"
                     "IRQ 45  allowed 0  effective 0           (nvme0q1, managed: one queue per CPU)\n"
                     "IRQ 46  allowed 1  effective 1           (nvme0q2, managed)\n";
        return 0;
    }

    std::cout << "default for new IRQs (hex mask): " << first_line("/proc/irq/default_smp_affinity") << "\n\n";
    int irqs = 0;
    int narrowed = 0;

    // one directory per IRQ under /proc/irq, plain text files inside
    // cost: open, read, close per file = 3 system calls, not hot path
    namespace fs = std::filesystem;
    try {
    for (const auto& dir : fs::directory_iterator("/proc/irq")) {
        if (!dir.is_directory()) continue;    // default_smp_affinity
        const fs::path p = dir.path();
        std::string allowed = first_line(p / "smp_affinity_list");
        std::string lands = first_line(p / "effective_affinity_list");
        std::cout << "IRQ " << p.filename().string()
                  << "  allowed " << allowed
                  << "  effective " << lands << '\n';
        ++irqs;
        if (lands != "-" && lands != allowed) ++narrowed;
    }
    } catch (const fs::filesystem_error& e) {                // a directory that vanished while we walked
        std::cout << "stopped early: " << e.what() << '\n';
    }

    std::cout << '\n' << irqs << " IRQ directories, " << narrowed
              << " where the effective list is narrower than the allowed list\n";
    if (irqs < 8)
        std::cout << "few IRQs: this looks like WSL or a virtual machine; a real machine shows one line per\n"
                     "NIC and NVMe queue, usually allowed on many CPUs and effective on exactly one\n";
    return 0;
}
