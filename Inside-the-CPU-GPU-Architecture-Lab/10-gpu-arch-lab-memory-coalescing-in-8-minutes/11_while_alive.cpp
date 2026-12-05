// Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 11: thank you
// Build: make 11_while_alive
//
// The imaginary tomjnet.h of the slide, written out: topics pushed back to back sit in touching slots.
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

// tomjnet.h
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 2; }                 // two episodes are left in this lab, then the demo ends
static Topic next_gpu_topic() {
    static const char* topics[] = {"PCIe and the GPU boundary", "read a GPU kernel like hardware"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> soa;
    while (alive()) {
        soa.push_back(next_gpu_topic());   // next: the PCIe boundary
        soa.push_back(viewer_request());   // contiguous, one trip
        subscribe();                       // lifetime benefit
    }

    std::cout << "topics queued: " << soa.size() << "\n";
    bool touching = true;
    for (std::size_t i = 0; i < soa.size(); ++i) {
        std::cout << "  [" << i << "] " << soa[i].name << "\n";
        if (i > 0) {
            auto prev = reinterpret_cast<std::uintptr_t>(&soa[i - 1]);
            auto here = reinterpret_cast<std::uintptr_t>(&soa[i]);
            touching = touching && here == prev + sizeof(Topic);
        }
    }
    std::cout << "every topic starts where the previous one ended: " << (touching ? "yes" : "no")
              << ", stride " << sizeof(Topic) << " bytes\n";
    return touching ? 0 : 1;
}
