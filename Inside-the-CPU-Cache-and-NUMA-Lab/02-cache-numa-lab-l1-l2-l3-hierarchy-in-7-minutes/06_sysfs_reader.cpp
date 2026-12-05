// L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 6: the same files from c++
// Build: make 06_sysfs_reader
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>

// one folder per cache of cpu0: index0 L1d, index1 L1i, index2 L2 ...
std::string field(int index, const std::string& name) {
    std::ifstream f("/sys/devices/system/cpu/cpu0/cache/index" +
                    std::to_string(index) + "/" + name);
    std::string value;
    std::getline(f, value);              // stays empty: file is missing
    return value;
}
// level, type, size, ways_of_associativity, number_of_sets,
// coherency_line_size, shared_cpu_list: who shares this cache
// size = ways x sets x line size: 12 x 64 x 64 B = 48 KiB

// "48K", "1024K", "16M" or a plain number of bytes; 0 when the text is empty or not a number
static std::uint64_t to_bytes(const std::string& text) {
    std::uint64_t n = 0;
    std::size_t i = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
        n = n * 10 + static_cast<std::uint64_t>(text[i] - '0');
        ++i;
    }
    if (i < text.size() && text[i] == 'K') n *= 1024;
    if (i < text.size() && text[i] == 'M') n *= 1024 * 1024;
    if (i < text.size() && text[i] == 'G') n *= 1024ull * 1024 * 1024;
    return n;
}

[[maybe_unused]] static std::string shown(const std::string& value) { return value.empty() ? "?" : value; }

int main() {
    // the arithmetic of the slide runs everywhere: a cache size is nothing but ways x sets x line size
    const std::uint64_t ways = 12, sets = 64, line = 64;
    std::cout << "typical L1d: " << ways << " ways x " << sets << " sets x " << line << " B line = "
              << ways * sets * line / 1024 << " KiB\n";
    std::cout << "lscpu and sysfs print that size as 48K: " << to_bytes("48K") << " B, "
              << (to_bytes("48K") == ways * sets * line ? "the same number" : "NOT the same number") << '\n';

#if defined(__linux__)
    int found = 0;
    for (int index = 0; index < 16; ++index) {
        const std::string level = field(index, "level");
        if (level.empty()) break;                        // no more index folders (or no sysfs at all)
        ++found;
        const std::string size = field(index, "size");
        const std::string w = field(index, "ways_of_associativity");
        const std::string s = field(index, "number_of_sets");
        const std::string l = field(index, "coherency_line_size");
        std::cout << "index" << index << ": L" << level << ' ' << shown(field(index, "type")) << ", size " << shown(size)
                  << ", ways " << shown(w) << ", sets " << shown(s) << ", line " << shown(l) << " B, shared by cpus "
                  << shown(field(index, "shared_cpu_list")) << '\n';
        const std::uint64_t product = to_bytes(w) * to_bytes(s) * to_bytes(l);
        if (product == 0)
            std::cout << "  ways, sets or line size not reported here (a hypervisor may hide them)\n";
        else if (product == to_bytes(size))
            std::cout << "  check: ways x sets x line = " << product << " B = size\n";
        else
            std::cout << "  ways x sets x line = " << product << " B, size says " << to_bytes(size)
                      << " B: the hypervisor reports its own numbers\n";
    }
    if (found == 0)
        std::cout << "no /sys/devices/system/cpu/cpu0/cache here: on real Linux hardware this prints one line per\n"
                     "cache (L1d, L1i, L2, L3) with its size, ways, sets, line size and the cpus that share it\n";
    else
        std::cout << "private caches list one core (and its hyperthread sibling); the shared L3 lists every core\n";
#else
    std::cout << "this sample needs Linux: it would print level, type, size, ways, sets, line size and\n"
                 "shared_cpu_list of every cache of cpu0 from /sys/devices/system/cpu/cpu0/cache/index*\n";
    std::cout << "probe from here: level of index0 is \"" << field(0, "level") << "\" (empty: the file is missing)\n";
#endif
    return 0;
}
