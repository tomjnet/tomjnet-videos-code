// Hardware Interrupts in 5 Minutes: From Device to Handler - slide 7: thank you
// Build: make 07_while_alive
// The imaginary tomjnet.h, written out: the channel as a vector table that delivers the next episodes.
#include <array>
#include <cstddef>
#include <iostream>

// ---- what "tomjnet.h" would hold ----
using Handler = void (*)();
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static void next_interrupt_topic() {
    static const char* topics[] = {"APIC and Interrupt Routing in 7 Minutes",
                                   "MSI and MSI-X in 7 Minutes: Interrupts as Messages",
                                   "Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ"};
    std::cout << "vector 32: next topic: " << topics[episodes] << "\n";
}
static void viewer_request() { std::cout << "vector 33: viewer request #" << episodes << "\n"; }
static std::size_t pending_vector() { return episodes == 1 ? 33u : 32u; }
static void deliver(const std::array<Handler, 256>& idt, std::size_t vector) {
    if (idt[vector]) idt[vector]();
}
static void subscribe() {
    std::cout << "  subscribed to TomJNet\n";
    ++episodes;
}
// ---- end of tomjnet.h ----

int main() {
    std::array<Handler, 256> idt{};     // the channel's vector table
    idt[32] = next_interrupt_topic;     // APIC routing is next
    idt[33] = viewer_request;           // your comment raises an IRQ
    while (alive()) {
        deliver(idt, pending_vector()); // top half: O(1)
        subscribe();                    // deferred work, never lost
    }
    return 0;
}
