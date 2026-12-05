// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 6: writes invalidate the other copy
// Build: make 06_mesi_write
// A model, not a measurement: it counts the messages real cores would exchange for the same accesses.
#include <iomanip>
#include <iostream>

// the model of slide 5
enum class St { M, E, S, I };           // one state per core, per line
struct Line { St core[2] = {St::I, St::I};
              int invalidations = 0; int transfers = 0; };

void read(Line& l, int c) {             // a read on core c
    int o = 1 - c;                      // the other core
    if (l.core[c] != St::I) return;     // M, E or S: L1 hit, no traffic
    if (l.core[o] == St::I) { l.core[c] = St::E; return; }  // from RAM
    l.core[o] = St::S;                  // M or E over there: now Shared
    l.core[c] = St::S;                  // one cache to cache transfer
    ++l.transfers;
}

// write on core c: needs ownership, the line must end in Modified
void write(Line& l, int c) {
    int o = 1 - c;                      // the other core
    if (l.core[c] == St::I && l.core[o] != St::I)
        ++l.transfers;                  // read for ownership: fetch it
    if (l.core[o] != St::I) {           // another valid copy exists
        l.core[o] = St::I;              // invalidate it, wait for ack
        ++l.invalidations;
    }
    l.core[c] = St::M;                  // from M or E: no traffic
}

static const char* name(St s) {
    switch (s) {
        case St::M: return "Modified ";
        case St::E: return "Exclusive";
        case St::S: return "Shared   ";
        default:    return "Invalid  ";
    }
}

static void show(const char* what, const Line& l) {
    std::cout << "  " << std::left << std::setw(16) << what
              << " core 0: " << name(l.core[0]) << "  core 1: " << name(l.core[1])
              << "  transfers " << l.transfers << "  invalidations " << l.invalidations << "\n";
}

int main() {
    std::cout << "the cheap paths: the line is already ours\n";
    Line a;
    read(a, 0);   show("read  on core 0", a);    // Exclusive
    write(a, 0);  show("write on core 0", a);    // Exclusive to Modified: silent
    write(a, 0);  show("write on core 0", a);    // Modified stays Modified: free
    const bool cheap_ok = a.invalidations == 0 && a.transfers == 0;

    std::cout << "\nthe expensive path from Shared: invalidate the other copy\n";
    Line b;
    read(b, 0);
    read(b, 1);   show("both cores read", b);
    write(b, 1);  show("write on core 1", b);    // Shared to Modified, core 0 goes to Invalid
    const bool shared_ok = b.invalidations == 1 && b.transfers == 1;

    std::cout << "\nthe expensive path from Invalid: read for ownership\n";
    write(b, 0);  show("write on core 0", b);    // fetch the line and invalidate core 1 in one request
    const bool rfo_ok = b.invalidations == 2 && b.transfers == 2;

    std::cout << "\ncheap paths without traffic: " << (cheap_ok ? "yes" : "NO")
              << "\nShared costs one invalidation: " << (shared_ok ? "yes" : "NO")
              << "\nInvalid costs a transfer plus an invalidation: " << (rfo_ok ? "yes" : "NO") << "\n";
    return (cheap_ok && shared_ok && rfo_ok) ? 0 : 1;
}
