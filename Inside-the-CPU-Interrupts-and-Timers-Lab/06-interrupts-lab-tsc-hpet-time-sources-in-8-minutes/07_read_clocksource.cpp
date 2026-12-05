// TSC, HPET and Hardware Time Sources in 8 Minutes - slide 7: reading the clocksource from c++
// Build: make 07_read_clocksource
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

// sysfs: one small text file per question, no root needed
const std::string dir =
    "/sys/devices/system/clocksource/clocksource0/";
std::string read_line(const std::string& path) {
    std::ifstream in(path);              // not Linux: empty string
    std::string line;
    std::getline(in, line);              // one open, one read
    return line;
}
// current_clocksource:   tsc               bare metal, healthy
// available_clocksource: tsc hpet acpi_pm
// in a VM: kvm-clock or hyperv_clocksource_tsc_page

// what the name means for the cost of a timestamp (x86 Linux names)
static const char* verdict(const std::string& name) {
    if (name == "tsc") return "fast path: the vDSO reads the TSC, no system call";
    if (name == "kvm-clock" || name == "hyperv_clocksource_tsc_page")
        return "fast path: a paravirtual clock, the vDSO reads the TSC plus a page of scale data";
    if (name == "hpet" || name == "acpi_pm")
        return "SLOW PATH: every timestamp is a system call plus a read on the chipset";
    return "not a name this sample knows: measure it with 09_back_to_back";
}

// the TSC flags of the first CPU in /proc/cpuinfo (empty when the file is missing)
static bool has_flag(const std::string& flags, const std::string& flag) {
    std::istringstream words(flags);
    std::string w;
    while (words >> w)
        if (w == flag) return true;
    return false;
}

static std::string cpu_flags() {
    std::ifstream in("/proc/cpuinfo");
    std::string line;
    while (std::getline(in, line))
        if (line.rfind("flags", 0) == 0) return line;
    return std::string();
}

int main() {
    const std::string current = read_line(dir + "current_clocksource");
    const std::string available = read_line(dir + "available_clocksource");

    if (current.empty()) {
        std::cout << "this sample needs Linux: it would print the active clocksource (tsc, hpet, acpi_pm,\n"
                     "kvm-clock, hyperv_clocksource_tsc_page), the candidates and the TSC flags of the CPU\n";
        std::cout << "checked: " << dir << "current_clocksource\n";
        return 0;
    }

    std::cout << "current_clocksource:   " << current << '\n';
    std::cout << "available_clocksource: " << available << '\n';
    std::cout << "verdict: " << verdict(current) << '\n';

    const std::string flags = cpu_flags();
    if (flags.empty()) {
        std::cout << "/proc/cpuinfo has no flags line here\n";
        return 0;
    }
    const char* names[] = {"tsc", "constant_tsc", "nonstop_tsc", "rdtscp", "tsc_reliable", "tsc_known_freq"};
    std::cout << "TSC flags of this CPU:\n";
    for (const char* n : names) std::cout << "  " << n << ": " << (has_flag(flags, n) ? "yes" : "no") << '\n';
    const bool invariant = has_flag(flags, "constant_tsc") && has_flag(flags, "nonstop_tsc");
    std::cout << (invariant ? "invariant TSC: constant rate, never stops\n"
                            : "no invariant TSC reported (a virtual machine may hide the flags)\n");
    return 0;
}
