// APIC and Interrupt Routing in 7 Minutes - slide 3: local apic: one per logical cpu
// Build: make 03_local_apic
// A portable model of the routing state of a local APIC. It does not touch the real registers:
// user space cannot program an APIC, only the kernel does.
#include <array>
#include <iostream>

// One local APIC per logical CPU: a model, not the real registers
struct LocalApic {
    unsigned id = 0;       // APIC ID: the address of this CPU
    int in_service = -1;   // vector being handled, -1 when idle
    int pending = -1;      // waits until the handler sends EOI
    bool accept(int vector) {            // higher vector wins
        if (vector <= in_service) { pending = vector; return false; }
        in_service = vector;
        return true;
    }
    int eoi() { in_service = pending; pending = -1; return in_service; }
};

static void show(const LocalApic& cpu) {
    std::cout << "    CPU " << cpu.id << ": in_service " << cpu.in_service
              << ", pending " << cpu.pending << "\n";
}

int main() {
    std::array<LocalApic, 4> cpus{};
    for (unsigned i = 0; i < cpus.size(); ++i) cpus[i].id = i;   // one APIC ID per logical CPU
    std::cout << "4 logical CPUs, 4 local APICs, all idle\n";
    for (const LocalApic& cpu : cpus) show(cpu);

    LocalApic& cpu2 = cpus[2];
    std::cout << "\nvector 46 (disk) arrives at CPU 2: "
              << (cpu2.accept(46) ? "accepted, handler runs" : "pending") << "\n";
    show(cpu2);
    std::cout << "vector 33 (keyboard) arrives while 46 is in service: "
              << (cpu2.accept(33) ? "accepted, handler runs" : "pending") << "\n";
    show(cpu2);

    int next = cpu2.eoi();
    std::cout << "\nEOI: the handler of 46 is done, the next vector in service is " << next << "\n";
    show(cpu2);
    next = cpu2.eoi();
    std::cout << "EOI again: in service is " << next << " (idle)\n";
    show(cpu2);

    std::cout << "\nthe model compares whole vectors and keeps one pending slot; a real local APIC keeps\n"
                 "one bit per vector and compares priority classes, the vector divided by 16:\n";
    for (int vector : {33, 46, 236}) {
        std::cout << "    vector " << vector << " -> priority class " << vector / 16 << "\n";
    }
    std::cout << "the other CPUs never noticed: every local APIC has its own state\n";
    show(cpus[0]);
    return 0;
}
