// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 14: thank you
// Build: make 14_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cpp_topic() {
    static const char* topics[] = {"PCIe and DMA Lab", "GPU and Accelerator Lab", "GPU Architecture Lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> tail;                 // p99.9 of ideas
    while (alive()) {
        tail.push_back(next_cpp_topic());    // PCIe and DMA Lab is next
        tail.push_back(viewer_request());    // measured, not guessed
        subscribe();                         // zero jitter
    }

    std::cout << "this playlist is complete; the next labs of the channel:\n";
    for (const Topic& t : tail) std::cout << "  " << t.name << "\n";
    std::cout << tail.size() << " topics queued\n";
    return 0;
}
