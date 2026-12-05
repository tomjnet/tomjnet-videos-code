// NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 9: place the thread and the buffer
// Build: make 09_place_thread
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#if defined(__linux__)
#include <filesystem>
#include <fstream>
#include <sched.h>
#include <system_error>
#include <thread>
#endif

// "16-31,48-63" as the kernel prints it in a cpulist file, turned into a list of CPU numbers. Portable.
static std::vector<int> parse_cpulist(const std::string& text) {
    std::vector<int> cpus;
    std::size_t i = 0;
    auto is_digit = [&]() { return i < text.size() && text[i] >= '0' && text[i] <= '9'; };
    auto number = [&]() {
        int v = 0;
        while (is_digit()) v = v * 10 + (text[i++] - '0');
        return v;
    };
    while (is_digit()) {
        const int first = number();
        int last = first;
        if (i < text.size() && text[i] == '-') { ++i; last = number(); }
        for (int cpu = first; cpu <= last; ++cpu) cpus.push_back(cpu);
        if (i < text.size() && text[i] == ',') ++i;
    }
    return cpus;
}

#if defined(__linux__)
static int read_int(const std::string& path) {
    std::ifstream in(path);
    int v = -1;
    if (!(in >> v)) return -1;                   // no such file: the same answer as "no NUMA information"
    return v;
}

static std::vector<int> cpus_of_node(int node) {
    std::ifstream in("/sys/devices/system/node/node" + std::to_string(node) + "/cpulist");
    std::string text;
    std::getline(in, text);
    std::vector<int> cpus;
    for (int cpu : parse_cpulist(text))
        if (cpu < CPU_SETSIZE) cpus.push_back(cpu);
    if (cpus.empty()) {                          // no node directory: every CPU is local
        const int n = static_cast<int>(std::thread::hardware_concurrency());
        for (int cpu = 0; cpu < (n > 0 ? n : 1); ++cpu) cpus.push_back(cpu);
    }
    return cpus;
}

// The first PCIe device that sysfs lists, as "0000:41:00.0". Empty on WSL and on many virtual machines.
static std::string first_pci_device() {
    std::error_code ec;
    std::filesystem::directory_iterator it("/sys/bus/pci/devices", ec);
    if (ec || it == std::filesystem::directory_iterator()) return "";
    return it->path().filename().string();
}
#endif

int main() {
    std::printf("cpulist parser: \"16-31,48-63\" is %zu CPUs, \"0-7\" is %zu CPUs\n",
                parse_cpulist("16-31,48-63").size(), parse_cpulist("0-7").size());

#if defined(__linux__)
    const std::string bdf = first_pci_device();
    if (bdf.empty())
        std::printf("no PCIe device in sysfs (WSL or a virtual machine): real hardware lists them all\n");
    else
        std::printf("device: %s\n", bdf.c_str());

    // the node of the device, then run and allocate on that node
    int node = read_int("/sys/bus/pci/devices/" + bdf + "/numa_node");
    std::printf("numa_node says %d\n", node);
    if (node < 0) node = 0;                  // -1: a single node machine
    cpu_set_t set;
    CPU_ZERO(&set);
    for (int cpu : cpus_of_node(node)) CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof set, &set);  // 1 system call, then we stay
    // first touch: a page lands on the node of the thread that writes it
    std::vector<char> buffer(64 << 20);      // written here, so local
    // the same from the shell, with no code change:
    // numactl --cpunodebind=1 --membind=1 ./feed_handler

    cpu_set_t now;
    CPU_ZERO(&now);
    if (sched_getaffinity(0, sizeof now, &now) == 0)
        std::printf("thread may run on %d CPUs of node %d, now on CPU %d\n", CPU_COUNT(&now), node, sched_getcpu());
    else
        std::printf("sched_getaffinity was refused: on real hardware the mask is the cpulist of the node\n");
    buffer[buffer.size() / 2] = 1;
    std::printf("buffer of %zu MiB written by this thread: first touch put its pages on node %d\n",
                buffer.size() >> 20, node);
    std::printf("check on real hardware: numastat -p PID, or the N0= and N1= fields of /proc/PID/numa_maps\n");
#else
    std::printf("this sample needs Linux: it would read numa_node of a PCIe device, pin the thread to the\n"
                "CPUs of that node with sched_setaffinity and first touch a 64 MiB buffer there\n");
#endif
    return 0;
}
