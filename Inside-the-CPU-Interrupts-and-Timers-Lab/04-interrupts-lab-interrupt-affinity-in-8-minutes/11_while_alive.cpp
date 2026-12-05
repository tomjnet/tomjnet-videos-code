// Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <string>
#include <vector>

// #include "tomjnet.h"     the imaginary header of the slide: these few lines stand in for it
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"Timer Interrupts and the Kernel Tick in 7 Minutes",
                                   "TSC, HPET and Hardware Time Sources in 8 Minutes",
                                   "clock_gettime in 8 Minutes: Measuring Short Events Correctly"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> todo;
    while (alive()) {
        todo.push_back(next_lab_topic());   // next: the kernel tick
        todo.push_back(viewer_request());   // no IRQ needed
        subscribe();                        // lifetime benefit
    }

    std::cout << "todo list of the Interrupts and Timers Lab:\n";
    for (const Topic& t : todo) std::cout << "  " << t.name << '\n';
    return 0;
}
