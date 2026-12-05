// SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 7: the lookup: first match wins
// Build: make 07_lookup
// A portable model. The loop is linear in the number of rules; a card does the same match in one step
// with a TCAM (all rows compared at once) or a hash table (exact matches).
#include <cstddef>
#include <cstdint>
#include <iostream>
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

// first match wins. On the card this is one TCAM or hash lookup
// at line rate: zero host CPU cycles, zero PCIe crossings
Rule* lookup(std::vector<Rule>& table, const Packet& p) {
    for (Rule& r : table) {
        bool port  = r.dst_port == 0 || r.dst_port == p.dst_port;
        bool proto = r.proto == 0 || r.proto == p.proto;
        if (port && proto) { ++r.hits; return &r; }
    }
    return nullptr;           // miss: the slow path decides
}

static const char* name(Action a) {
    switch (a) {
        case Action::Drop:    return "drop on the card";
        case Action::ToQueue: return "steer to a queue";
        case Action::ToHost:  return "send to the host kernel";
    }
    return "?";
}

static void show(std::vector<Rule>& table, const Packet& p) {
    std::cout << "  src host " << (p.src_ip & 255u) << "  port " << p.dst_port << "  proto " << static_cast<int>(p.proto) << "  ->  ";
    Rule* r = lookup(table, p);
    if (r == nullptr) {
        std::cout << "miss: slow path\n";
        return;
    }
    std::cout << "row " << (r - table.data()) << ", " << name(r->action);
    if (r->action == Action::ToQueue) std::cout << " " << r->queue;
    std::cout << '\n';
}

int main() {
    std::vector<Rule> table = {
        {23,   6,  Action::Drop,    0, 0},
        {443,  6,  Action::ToQueue, 0, 0},
        {5001, 17, Action::ToQueue, 1, 0},
    };
    const std::vector<Packet> packets = {
        {0x0A000001u, 443, 6}, {0x0A000002u, 23, 6}, {0x0A000003u, 5001, 17},
        {0x0A000004u, 443, 6}, {0x0A000005u, 8080, 6}, {0x0A000006u, 443, 17},
    };

    std::cout << "exact rules only: an unknown service is a miss\n";
    for (const Packet& p : packets) show(table, p);

    std::cout << "\ncounters kept by the card\n";
    for (std::size_t i = 0; i < table.size(); ++i)
        std::cout << "  row " << i << ": port " << table[i].dst_port << ", hits " << table[i].hits << '\n';

    // order matters: a wildcard row in front shadows every row behind it
    std::vector<Rule> shadowed = table;
    for (Rule& r : shadowed) r.hits = 0;
    shadowed.insert(shadowed.begin(), Rule{0, 6, Action::ToHost, 0, 0});   // any TCP port: to the host
    std::cout << "\nthe same packets with a wildcard row (any TCP port) inserted in front\n";
    for (const Packet& p : packets) show(shadowed, p);
    std::cout << "  the drop rule for telnet has " << shadowed[1].hits << " hits now: the wildcard took its packets\n";

    // the cost the slide names: the model loops, the hardware does not
    std::cout << "\nworst case compares in this model: " << table.size() << " per packet (linear in the rules)\n";
    std::cout << "on the card: 1 lookup per packet whatever the table size (TCAM or hash)\n";

    // correctness check: six packets, two of them misses, so four hits in the first table
    std::uint64_t hits = 0;
    for (const Rule& r : table) hits += r.hits;
    if (hits != 4 || shadowed[1].hits != 0) {
        std::cout << "FAILED: unexpected hit counters\n";
        return 1;
    }
    return 0;
}
