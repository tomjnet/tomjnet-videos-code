// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cpp_topic() {
    static const char* topics[] = {"interrupts against busy polling",
                                   "jitter and tail latency: a measurement lab",
                                   "the PCIe and DMA Lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> batch;                // one clock read pair
    while (alive()) {
        batch.push_back(next_cpp_topic());   // busy polling is next
        batch.push_back(viewer_request());   // cost divided by n
        subscribe();                         // lifetime benefit
    }

    std::cout << "topics in the batch:\n";
    for (const Topic& t : batch) std::cout << "  " << t.name << '\n';
    return 0;
}
