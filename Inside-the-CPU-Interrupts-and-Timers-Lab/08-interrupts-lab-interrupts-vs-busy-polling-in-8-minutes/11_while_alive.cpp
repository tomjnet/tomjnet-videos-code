// Interrupts vs Busy Polling in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"Jitter and Tail Latency: A Measurement Lab in 10 Minutes",
                                   "PCIe and DMA Lab: how devices reach memory",
                                   "GPU and Accelerator Lab: when to leave the CPU"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> todo;
    while (alive()) {
        todo.push(next_lab_topic());     // jitter and tail latency
        todo.push(viewer_request());     // never polled, always heard
        subscribe();                     // lifetime benefit
    }

    std::cout << "queued topics, first in first out:\n";
    while (!todo.empty()) {
        std::cout << "  " << todo.front().name << "\n";
        todo.pop();
    }
    return 0;
}
