// Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 3: cpu masks: hex and list
// Build: make 03_mask_to_list
#include <algorithm>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

// smp_affinity is a hex mask: bit n set = CPU n may take the IRQ
std::string mask_to_list(std::uint64_t mask) {    // f0 -> 4,5,6,7
    std::string list;
    for (int cpu = 0; cpu < 64; ++cpu)
        if ((mask >> cpu) & 1u)                   // one test per CPU
            list += (list.empty() ? "" : ",") + std::to_string(cpu);
    return list;
}

// The kernel prints runs as ranges (4-7). Same walk, but a run of set bits becomes first-last.
static std::string mask_to_ranges(std::uint64_t mask) {
    std::string list;
    for (int cpu = 0; cpu < 64; ++cpu) {
        if (!((mask >> cpu) & 1u)) continue;
        int last = cpu;
        while (last < 63 && ((mask >> (last + 1)) & 1u)) ++last;
        if (!list.empty()) list += ",";
        list += std::to_string(cpu);
        if (last > cpu) list += "-" + std::to_string(last);
        cpu = last;
    }
    return list;
}

// The other direction: "0,2,4-7" -> mask. Returns 0 for text that is not a CPU list.
static std::uint64_t list_to_mask(const std::string& list) {
    std::uint64_t mask = 0;
    std::size_t pos = 0;
    while (pos < list.size()) {
        std::size_t end = list.find(',', pos);
        if (end == std::string::npos) end = list.size();
        const std::string item = list.substr(pos, end - pos);
        const std::size_t dash = item.find('-');
        try {
            const int first = std::stoi(item.substr(0, dash));
            const int last = dash == std::string::npos ? first : std::stoi(item.substr(dash + 1));
            if (first < 0 || last > 63 || first > last) return 0;
            for (int cpu = first; cpu <= last; ++cpu) mask |= std::uint64_t{1} << cpu;
        } catch (const std::exception&) {
            return 0;
        }
        pos = end + 1;
    }
    return mask;
}

// Above 32 CPUs the file shows groups of 8 hex digits, highest first: "00000003,ffffffff".
static std::uint64_t parse_kernel_mask(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), ','), text.end());
    return std::stoull(text, nullptr, 16);
}

static std::string to_hex(std::uint64_t mask) {
    const char* digits = "0123456789abcdef";
    std::string out;
    do {
        out.insert(out.begin(), digits[mask & 0xfu]);
        mask >>= 4;
    } while (mask != 0);
    return out;
}

int main() {
    auto mask = std::stoull("f0", nullptr, 16);       // 0xf0 = 1111 0000

    std::cout << "smp_affinity f0 as bits, CPU7 on the left: ";
    for (int cpu = 7; cpu >= 0; --cpu) std::cout << ((mask >> cpu) & 1u) << (cpu == 4 ? " " : "");
    std::cout << "\n  mask_to_list   : " << mask_to_list(mask)
              << "\n  as the kernel  : " << mask_to_ranges(mask) << "   (smp_affinity_list)\n\n";

    std::cout << "hex mask -> list\n";
    const char* masks[] = {"1", "3", "4", "f", "f0", "55", "ff00", "00000003,ffffffff"};
    for (const char* text : masks) {
        const std::uint64_t m = parse_kernel_mask(text);
        std::cout << "  " << text << "  ->  " << mask_to_ranges(m) << '\n';
    }

    std::cout << "\nlist -> hex mask (what you would echo into smp_affinity)\n";
    int failures = 0;
    const char* lists[] = {"0", "2", "0-1", "4-7", "0,2,5", "2-3,6-7", "0-33"};
    for (const char* text : lists) {
        const std::uint64_t m = list_to_mask(text);
        const bool round_trip = mask_to_ranges(m) == text;
        if (!round_trip) ++failures;
        std::cout << "  " << text << "  ->  " << to_hex(m) << (round_trip ? "" : "   ROUND TRIP FAILED") << '\n';
    }

    std::cout << "\nmoving IRQ 27 to CPU 2 only: echo " << to_hex(list_to_mask("2"))
              << " into smp_affinity, or echo 2 into smp_affinity_list\n";
    return failures == 0 ? 0 : 1;
}
