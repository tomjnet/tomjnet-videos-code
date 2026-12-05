// NUMA Topology and Memory Placement in 9 Minutes - slide 6: the topology from c++: sysfs
// Build: make 06_read_nodes
#include <cstddef>
#include <iostream>
#include <string>

#if defined(__linux__)
#include <fstream>
#endif

// "0-15,32-47" is 32 logical CPUs: the range notation of cpulist and of lscpu (portable, no Linux needed)
static int count_cpus(const std::string& list) {
    int total = 0;
    std::size_t pos = 0;
    while (pos < list.size()) {
        std::size_t comma = list.find(',', pos);
        if (comma == std::string::npos) comma = list.size();
        const std::string part = list.substr(pos, comma - pos);
        const std::size_t dash = part.find('-');
        if (!part.empty()) {
            const int first = std::stoi(part.substr(0, dash));
            const int last = dash == std::string::npos ? first : std::stoi(part.substr(dash + 1));
            total += last - first + 1;
        }
        pos = comma + 1;
    }
    return total;
}

#if defined(__linux__)
static int count_nodes(const std::string& base) {
    int nodes = 0;
    while (nodes < 64 && std::ifstream(base + std::to_string(nodes) + "/cpulist")) ++nodes;
    return nodes;
}
#endif

int main() {
    std::cout << "typical two socket server: node0 cpulist 0-15,32-47 = " << count_cpus("0-15,32-47")
              << " logical CPUs, distance row \"10 21\" = local 10, remote 21\n\n";

#if defined(__linux__)
    // sysfs: one folder per NUMA node, plain text files inside
    const std::string base = "/sys/devices/system/node/node";
    for (int n = 0; n < 64; ++n) {
        std::ifstream cpus(base + std::to_string(n) + "/cpulist");
        if (!cpus) break;                  // no more nodes
        std::ifstream dist(base + std::to_string(n) + "/distance");
        std::string c, d;
        std::getline(cpus, c);             // "0-15,32-47"
        std::getline(dist, d);             // "10 21": local, remote
        std::cout << "node " << n << " cpus " << c
                  << " distance " << d << '\n';
        std::cout << "  = " << count_cpus(c) << " logical CPUs on this node\n";
    }

    const int nodes = count_nodes(base);
    if (nodes == 0) {
        std::cout << "no " << base << "0 folder: this kernel exposes no NUMA information\n"
                  << "on a two socket server you would see node 0 and node 1 with distances 10 and 21\n";
    } else if (nodes == 1) {
        std::cout << "\none node: every access is local, nothing to place\n"
                  << "(WSL, laptops and most virtual machines report this; a two socket server shows two rows)\n";
    } else {
        std::cout << '\n' << nodes << " nodes: placement matters here, run 07 and 08 next\n";
    }
#else
    std::cout << "this sample needs Linux: it would list /sys/devices/system/node/nodeN with the cpulist\n"
              << "and the distance row of every NUMA node\n";
#endif
    return 0;
}
