// APIC and Interrupt Routing in 7 Minutes - slide 6: route a pin to a cpu: the model
// Build: make 06_route
// The two halves together: the I/O APIC table picks the vector and the CPU, the local APIC of that CPU
// checks the priority. A portable model with deterministic output; nothing here touches real hardware.
#include <array>
#include <iostream>

struct LocalApic {                       // slide 3
    unsigned id = 0;
    int in_service = -1;
    int pending = -1;
    bool accept(int vector) {
        if (vector <= in_service) { pending = vector; return false; }
        in_service = vector;
        return true;
    }
    int eoi() { in_service = pending; pending = -1; return in_service; }
};

struct Redirection {                     // slide 4
    unsigned char vector = 0;
    unsigned char dest = 0;
    bool masked = true;
};

static std::array<Redirection, 24> table{};
static std::array<LocalApic, 4> cpus{};

// A pin goes high: read its entry, send the vector to one CPU
void raise_pin(int pin);                 // declared first: the slide's line below stays verbatim
void raise_pin(int pin) {
    const Redirection& r = table[pin];
    if (r.masked) { std::cout << "pin " << pin << " masked\n"; return; }
    LocalApic& cpu = cpus[r.dest];       // destination: an APIC ID
    bool now = cpu.accept(r.vector);     // priority check in the CPU
    std::cout << "pin " << pin << " -> vector " << int(r.vector)
              << " -> CPU " << cpu.id
              << (now ? ": handler runs\n" : ": pending\n");
}

int main() {
    for (unsigned i = 0; i < cpus.size(); ++i) cpus[i].id = i;
    table[1]  = {33, 0, false};          // keyboard
    table[8]  = {40, 3, false};          // clock (rtc)
    table[14] = {46, 2, false};          // disk
    table[17] = {49, 1, false};          // network card
    table[12] = {44, 2, false};          // mouse: same CPU as the disk, lower vector

    std::cout << "four sources, four CPUs:\n";
    raise_pin(1);
    raise_pin(8);
    raise_pin(14);
    raise_pin(17);
    raise_pin(5);                        // nobody asked for pin 5: still masked

    std::cout << "\nthe disk handler is still running on CPU 2 and the mouse fires:\n";
    raise_pin(12);
    int next = cpus[2].eoi();
    std::cout << "CPU 2 sends EOI for vector 46: vector " << next << " is delivered now\n";
    cpus[2].eoi();

    std::cout << "\nrewrite one entry (what a write to smp_affinity asks the kernel to do):\n";
    cpus[0].eoi();                       // the keyboard handler finished
    cpus[3].eoi();                       // the clock handler finished too
    table[1].dest = 3;
    raise_pin(1);
    std::cout << "same pin, same vector, another CPU: routing is a table, not a wire\n";

    int busy = 0;
    for (const LocalApic& cpu : cpus) busy += cpu.in_service >= 0 ? 1 : 0;
    std::cout << "handlers still in service: " << busy << " (CPU 1 and CPU 3 have not sent EOI)\n";
    return busy == 2 ? 0 : 1;            // a correctness check of the model, not a timing
}
