// TSC, HPET and Hardware Time Sources in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cpp_topic() {
    static const char* topics[] = {"clock_gettime: measuring short events correctly",
                                   "interrupts vs busy polling",
                                   "jitter and tail latency: a measurement lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> timeline;             // ordered by TSC
    while (alive()) {
        timeline.push_back(next_cpp_topic()); // clock_gettime is next
        timeline.push_back(viewer_request()); // stamped in 20 ns
        subscribe();                          // lifetime benefit
    }

    std::cout << "topics on the timeline:\n";
    for (const Topic& t : timeline) std::cout << "  " << t.name << '\n';
    return 0;
}
