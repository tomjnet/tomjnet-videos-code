// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 7: replaying a trace: the ping pong
// Build: make 07_trace
// A model, not a measurement. Change the trace and watch the states.
#include <iomanip>
#include <iostream>

// the model of slides 5 and 6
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
    std::cout << "the walk from the state diagram\n";
    Line x;                                  // both cores start Invalid
    show("start", x);
    read(x, 0);                              // I to E: only copy, from RAM
    show("read  on core 0", x);
    write(x, 0);                             // E to M: silent, no traffic
    show("write on core 0", x);
    read(x, 1);                              // core 0 M to S, core 1 I to S
    show("read  on core 1", x);
    write(x, 1);                             // core 1 S to M, core 0 to I
    show("write on core 1", x);

    std::cout << "\nthe first two rounds of the ping pong, on a copy of the line\n";
    Line peek = x;
    for (int i = 0; i < 2; ++i) {
        write(peek, 0);  show("write on core 0", peek);
        write(peek, 1);  show("write on core 1", peek);
    }

    for (int i = 0; i < 1000; ++i) {         // ping pong: two writers
        write(x, 0);                         // every write invalidates
        write(x, 1);                         // the copy of the other core
    }
    std::cout << "\nafter 2000 writes\n";
    show("two writers", x);

    Line y;                                  // the same 2000 writes from a single core
    for (int i = 0; i < 2000; ++i) write(y, 0);
    show("one writer", y);

    std::cout << "\ntwo writers: " << x.invalidations << " invalidations, one writer: " << y.invalidations
              << "\nsame writes, same data: the only difference is who else touches the line\n";
    return (x.invalidations == 2001 && y.invalidations == 0) ? 0 : 1;
}
