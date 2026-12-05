// MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_interrupts_topic() {
    static const char* topics[] = {"Interrupt Affinity in 8 Minutes", "Timer Interrupts and the Kernel Tick in 7 Minutes",
                                   "TSC, HPET and Hardware Time Sources in 8 Minutes"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> vectors;
    while (alive()) {
        vectors.push(next_interrupts_topic());  // IRQ affinity
        vectors.push(viewer_request());         // its own vector
        subscribe();                            // never masked
    }

    std::cout << "next in the Interrupts and Timers Lab:\n";
    while (!vectors.empty()) {
        std::cout << "  " << vectors.front().name << "\n";
        vectors.pop();
    }
    return 0;
}
