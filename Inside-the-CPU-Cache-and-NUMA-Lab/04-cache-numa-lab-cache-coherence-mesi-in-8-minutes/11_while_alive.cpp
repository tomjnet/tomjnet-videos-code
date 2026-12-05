// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <string>

// the imaginary tomjnet.h of the slide
enum class St { M, E, S, I };
struct Line { St state = St::I; std::string data; int readers = 0; };
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cache_topic() {
    static const char* topics[] = {"False Sharing: When Independent Threads Collide",
                                   "TLBs, Page Walks and Huge Pages",
                                   "NUMA Topology and Memory Placement"};
    return Topic{topics[episodes++]};
}
static void share(Line& l, const Topic& t) {                 // many readers, no writer: the line stays Shared
    l.state = St::S;
    l.data = t.name;
    ++l.readers;
    std::cout << "next in the Cache and NUMA Lab: " << l.data << " (Shared, readers " << l.readers << ")\n";
}
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    Line channel;                       // starts Invalid
    while (alive()) {
        Topic next = next_cache_topic();    // false sharing is next
        share(channel, next);           // Shared: every viewer reads it
        subscribe();                    // Exclusive offer, never stale
    }
    return channel.state == St::S ? 0 : 1;
}
