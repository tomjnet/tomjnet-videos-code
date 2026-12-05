// SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 4: match and action: the programmable data path
// Build: make 04_match_action
// A portable model of one match and action table. It is not a device API: a real card is loaded
// through its driver (tc flower, P4 runtime, an offloaded eBPF program), but the rows look like this.
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

// one packet header, as the parser of the card sees it
struct Packet { std::uint32_t src_ip; std::uint16_t dst_port;
                std::uint8_t proto; };
enum class Action { Drop, ToQueue, ToHost };

struct Rule {                 // one row of the match and action table
    std::uint16_t dst_port;   // match: exact, 0 means any port
    std::uint8_t  proto;      // match: 6 TCP, 17 UDP, 0 means any
    Action        action;     // what the card does on a hit
    int           queue;      // ToQueue: which receive queue
    std::uint64_t hits;       // counter kept by the card
};

static const char* name(Action a) {
    switch (a) {
        case Action::Drop:    return "drop on the card";
        case Action::ToQueue: return "steer to a queue";
        case Action::ToHost:  return "send to the host kernel";
    }
    return "?";
}

static void print_ip(std::uint32_t ip) {
    std::cout << ((ip >> 24) & 255u) << '.' << ((ip >> 16) & 255u) << '.' << ((ip >> 8) & 255u) << '.' << (ip & 255u);
}

int main() {
    // the policy an operator would push from the control plane
    std::vector<Rule> table = {
        {23,   6,  Action::Drop,    0, 0},    // telnet: filtered on the card
        {443,  6,  Action::ToQueue, 0, 0},    // web traffic: queue 0
        {5001, 17, Action::ToQueue, 1, 0},    // market data: queue 1
        {0,    0,  Action::ToHost,  0, 0},    // anything else: the host decides
    };

    std::cout << "match and action table (first match wins)\n";
    std::cout << "  row  dst_port  proto  action\n";
    for (std::size_t i = 0; i < table.size(); ++i) {
        const Rule& r = table[i];
        std::cout << "  " << i << "    ";
        if (r.dst_port == 0) std::cout << "any     "; else std::cout << r.dst_port << (r.dst_port < 1000 ? "     " : "    ");
        if (r.proto == 0) std::cout << "  any    "; else std::cout << "  " << static_cast<int>(r.proto) << (r.proto < 10 ? "      " : "     ");
        std::cout << name(r.action);
        if (r.action == Action::ToQueue) std::cout << " (queue " << r.queue << ")";
        std::cout << ", hits " << r.hits << '\n';
    }

    // what the parser extracts from one packet: three header fields, nothing else
    Packet p{0x0A000005u, 5001, 17};
    std::cout << "\none parsed packet: src ";
    print_ip(p.src_ip);
    std::cout << ", dst_port " << p.dst_port << ", proto " << static_cast<int>(p.proto) << " (UDP)\n";

    // the size of a row is what decides how many flows fit on the card
    const std::size_t row = sizeof(Rule);
    std::cout << "\nsizeof(Rule) in this model: " << row << " bytes\n";
    std::cout << "rows in 1 MiB of table memory: " << (1024u * 1024u) / row << '\n';
    std::cout << "a real card holds from thousands to a few million entries: check the data sheet\n";
    return 0;
}
