// CPU Pinning and a Complete Latency Experiment - slide 13: thank you
// Build: make 13_while_alive
#include <iostream>
#include <string>
#include <vector>

#if defined(__linux__)
#include <cerrno>
#include <cstring>
#include <sched.h>
#endif

// ---- the imaginary tomjnet.h of the slide ----
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"Scheduler and CPU Affinity Lab: how Linux picks the next thread",
                                   "Scheduler and CPU Affinity Lab: context switches and migration",
                                   "Scheduler and CPU Affinity Lab: isolated cores and IRQ affinity"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        std::cout << "sched_setaffinity(CPU " << cpu << ") refused: " << std::strerror(errno) << " (running unpinned)\n";
        return false;
    }
    std::cout << "pinned to CPU " << sched_getcpu() << '\n';
    return true;
#else
    std::cout << "this sample needs Linux: it would pin the thread to CPU " << cpu << " before building the list\n";
    return false;
#endif
}
// ---- end of tomjnet.h ----

int main() {
    pin_to_cpu(2);                        // no migrations from here
    std::vector<Topic> lab;               // first touch after pinning
    while (alive()) {
        lab.push_back(next_lab_topic());  // Scheduler and Affinity
        lab.push_back(viewer_request());  // the p99.9 of the comments
        subscribe();                      // lifetime benefit
    }

    std::cout << "next on the channel:\n";
    for (const Topic& topic : lab) std::cout << "  " << topic.name << '\n';
    return 0;
}
