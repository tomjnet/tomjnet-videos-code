// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 5: mesi as a model in c++
// Build: make 05_mesi_model
// A model, not a measurement: the real state bits live inside the CPU and no program can read them.
#include <iomanip>
#include <iostream>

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
    std::cout << "MESI model: two cores, one cache line, reads only\n";
    Line x;
    show("start", x);
    read(x, 0);  show("read  on core 0", x);     // Invalid to Exclusive: loaded from RAM, the only copy
    read(x, 0);  show("read  on core 0", x);     // a hit: nothing changes
    read(x, 1);  show("read  on core 1", x);     // core 0 supplies the data: both Shared, one transfer
    for (int i = 0; i < 1000; ++i) { read(x, 0); read(x, 1); }
    show("2000 more reads", x);

    std::cout << "\nreads never invalidate anybody: " << x.invalidations << " invalidations, "
              << x.transfers << " transfer in total\n"
              << "that is why read mostly data scales across cores\n";
    return (x.invalidations == 0 && x.transfers == 1) ? 0 : 1;
}
