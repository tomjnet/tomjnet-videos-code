// SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 8: filter and steer: run the traffic
// Build: make 08_run_traffic
// A portable model of a SmartNIC data plane with a control plane behind it. The table starts empty:
// the first packet of every service misses, goes up the slow path and comes back as a rule.
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

struct Packet { std::uint32_t src_ip; std::uint16_t dst_port;
                std::uint8_t proto; };
enum class Action { Drop, ToQueue, ToHost };

struct Rule {
    std::uint16_t dst_port;   // match: exact, 0 means any port
    std::uint8_t  proto;      // match: 6 TCP, 17 UDP, 0 means any
    Action        action;
    int           queue;
    std::uint64_t hits;
};

static Rule* lookup(std::vector<Rule>& table, const Packet& p) {
    for (Rule& r : table) {
        bool port  = r.dst_port == 0 || r.dst_port == p.dst_port;
        bool proto = r.proto == 0 || r.proto == p.proto;
        if (port && proto) { ++r.hits; return &r; }
    }
    return nullptr;
}

// the control plane: software that knows the policy. It runs once per new service, not per packet.
static Rule control_plane(const Packet& p) {
    if (p.dst_port == 23 && p.proto == 6)    return Rule{p.dst_port, p.proto, Action::Drop, 0, 0};
    if (p.dst_port == 443 && p.proto == 6)   return Rule{p.dst_port, p.proto, Action::ToQueue, 0, 0};
    if (p.dst_port == 5001 && p.proto == 17) return Rule{p.dst_port, p.proto, Action::ToQueue, 1, 0};
    return Rule{p.dst_port, p.proto, Action::ToHost, 0, 0};    // unknown service: the host kernel keeps it
}

static const char* name(Action a) {
    switch (a) {
        case Action::Drop:    return "drop on the card";
        case Action::ToQueue: return "steer to queue";
        case Action::ToHost:  return "send to the host kernel";
    }
    return "?";
}

// five services with fixed weights. The raw mt19937 output is the same on every toolchain;
// std::uniform_int_distribution is not, so the weights are applied by hand.
static std::vector<Packet> make_traffic(std::size_t n) {
    std::mt19937 rng(20260917u);
    std::vector<Packet> traffic;
    traffic.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint32_t pick = static_cast<std::uint32_t>(rng() % 100u);
        const std::uint32_t src = 0x0A000000u + static_cast<std::uint32_t>(rng() % 250u) + 1u;
        if (pick < 50)      traffic.push_back(Packet{src, 443, 6});     // 50 percent web
        else if (pick < 80) traffic.push_back(Packet{src, 5001, 17});   // 30 percent market data
        else if (pick < 90) traffic.push_back(Packet{src, 23, 6});      // 10 percent telnet scans
        else if (pick < 96) traffic.push_back(Packet{src, 22, 6});      //  6 percent ssh
        else                traffic.push_back(Packet{src, 8080, 6});    //  4 percent an unknown service
    }
    return traffic;
}

static double percent(std::uint64_t part, std::uint64_t whole) {
    return 100.0 * static_cast<double>(part) / static_cast<double>(whole);
}

int main() {
    const std::vector<Packet> traffic = make_traffic(100000);
    std::vector<Rule> table;                   // empty: the control plane fills it
    std::uint64_t to_host_kernel = 0;
    std::uint64_t dropped_on_card = 0;
    std::uint64_t steered[2] = {0, 0};
    std::uint64_t misses = 0;

    // data plane: every packet. control plane: only the misses
    for (const Packet& p : traffic) {
        Rule* r = lookup(table, p);
        if (r == nullptr) {                     // miss: slow path
            ++to_host_kernel;                   // one PCIe crossing
            table.push_back(control_plane(p));  // install the rule
            ++misses;
        } else if (r->action == Action::Drop) {
            ++dropped_on_card;                  // host never saw it
        } else if (r->action == Action::ToQueue) {
            ++steered[r->queue];                // DMA to the app queue
        } else { ++to_host_kernel; }            // policy: host decides
    }

    const std::uint64_t total = traffic.size();
    const std::uint64_t on_card = dropped_on_card + steered[0] + steered[1];
    std::cout << "first packet: src 10.0.0." << (traffic[0].src_ip & 255u) << ", port " << traffic[0].dst_port << '\n';
    std::cout << "packets: " << total << ", rules installed by the control plane: " << table.size()
              << " (one miss each: " << misses << " misses)\n\n";

    std::cout << "table after the run\n";
    for (std::size_t i = 0; i < table.size(); ++i) {
        const Rule& r = table[i];
        std::cout << "  row " << i << ": port " << r.dst_port << " proto " << static_cast<int>(r.proto) << " -> " << name(r.action);
        if (r.action == Action::ToQueue) std::cout << " " << r.queue;
        std::cout << ", hits " << r.hits << '\n';
    }

    std::cout << "\nhandled on the card:        " << on_card << " (" << percent(on_card, total) << " percent)\n";
    std::cout << "  dropped, never crossed PCIe: " << dropped_on_card << '\n';
    std::cout << "  steered by DMA to queue 0:   " << steered[0] << '\n';
    std::cout << "  steered by DMA to queue 1:   " << steered[1] << '\n';
    std::cout << "reached the host kernel:    " << to_host_kernel << " (" << percent(to_host_kernel, total) << " percent)\n";

    // the claim of the slide as arithmetic. 1 microsecond of kernel work per packet is a typical
    // order of magnitude, not a measurement: put in the number you measure on your own host.
    const double kernel_us_per_packet = 1.0;
    const double packets_per_second = 1000000.0;
    const double cores_before = kernel_us_per_packet * packets_per_second / 1000000.0;
    const double cores_after = cores_before * static_cast<double>(to_host_kernel) / static_cast<double>(total);
    std::cout << "\nmodel: " << kernel_us_per_packet << " microsecond of host kernel work per packet (typical), 1000000 packets per second\n";
    std::cout << "  host cores busy with packets, no offload:   " << cores_before << '\n';
    std::cout << "  host cores busy with packets, with offload: " << cores_after << '\n';
    std::cout << "  cores given back to the application:        " << cores_before - cores_after << '\n';

    // correctness check: every packet is counted exactly once, and one miss installs one rule
    if (on_card + to_host_kernel != total || misses != table.size()) {
        std::cout << "FAILED: a packet was lost or counted twice\n";
        return 1;
    }
    return 0;
}
