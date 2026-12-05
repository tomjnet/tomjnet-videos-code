// APIC and Interrupt Routing in 7 Minutes - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <queue>
#include <string>

// The imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_interrupt_topic() {
    static const char* topics[] = {"MSI and MSI-X in 7 Minutes", "Interrupt Affinity in 8 Minutes",
                                   "Timer Interrupts and the Kernel Tick in 7 Minutes"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> lab;
    while (alive()) {
        lab.push(next_interrupt_topic());  // next: MSI and MSI-X
        lab.push(viewer_request());        // routed to this CPU
        subscribe();                       // no EOI needed
    }

    std::cout << "queued in the lab, in order:\n";
    while (!lab.empty()) {
        std::cout << "  " << lab.front().name << "\n";
        lab.pop();
    }
    return 0;
}
