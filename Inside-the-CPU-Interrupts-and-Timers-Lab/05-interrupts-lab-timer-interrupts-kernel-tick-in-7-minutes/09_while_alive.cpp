// Timer Interrupts and the Kernel Tick in 7 Minutes - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <queue>
#include <string>

// The imaginary "tomjnet.h" of the slide.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_timer_topic() {
    static const char* topics[] = {"TSC, HPET and hardware time sources",
                                   "clock_gettime: measuring short events",
                                   "interrupts vs busy polling"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> todo;
    while (alive()) {
        todo.push(next_timer_topic());   // next: TSC, HPET, clocksource
        todo.push(viewer_request());     // no tick needed to wake us
        subscribe();                     // one shot, lasts forever
    }

    std::cout << "queued topics, oldest first:\n";
    while (!todo.empty()) {
        std::cout << "  " << todo.front().name << '\n';
        todo.pop();
    }
    return 0;
}
