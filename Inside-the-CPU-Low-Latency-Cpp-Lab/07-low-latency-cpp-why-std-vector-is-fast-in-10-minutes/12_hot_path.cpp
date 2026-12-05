// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 12: hot path rules
// Build: make 12_hot_path
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

// what the slide assumes: an event type, a known maximum, a source of events and a consumer
struct Event { int id; int price; };
static const std::size_t max_events = 1024;

static std::mt19937 rng(7);                  // fixed seed: two runs and two toolchains do the same work
static std::size_t pending = 0;              // events left in the current burst
static int next_id = 0;
static std::uint64_t checksum = 0;

static bool poll(Event& ev) {                // hands out the events of the current burst, one by one
    if (pending == 0) return false;
    --pending;
    ev = Event{next_id++, static_cast<int>(rng() % 1000)};
    return true;
}

static void process(const std::vector<Event>& events) {
    for (const Event& e : events) checksum += static_cast<std::uint64_t>(e.price);   // one contiguous pass
}

std::vector<Event> batch;                // lives across events

void setup();
void on_burst();

void setup() { batch.reserve(max_events); }  // allocate once, early

void on_burst() {                        // the hot path
    batch.clear();                       // size 0, capacity kept
    Event ev;
    while (poll(ev)) batch.push_back(ev);    // no malloc, no move
    process(batch);                      // one contiguous pass
}
// reserve, reuse, never allocate while handling an event

int main() {
    setup();
    const Event* block = batch.data();
    const std::size_t capacity = batch.capacity();

    const int bursts = 10000;
    bool moved = false;
    std::size_t largest = 0;
    for (int i = 0; i < bursts; ++i) {
        pending = 1 + rng() % max_events;    // a burst of 1 to max_events events
        if (pending > largest) largest = pending;
        on_burst();
        if (batch.data() != block || batch.capacity() != capacity) moved = true;
    }

    std::cout << bursts << " bursts, " << next_id << " events, largest burst " << largest << " of " << max_events << "\n";
    std::cout << "capacity at setup " << capacity << ", capacity now " << batch.capacity() << "\n";
    std::cout << "the block moved or grew during the run: " << (moved ? "yes" : "no")
              << " (no means: not one allocation on the hot path)\n";
    std::cout << "checksum of the prices: " << checksum << "\n";
    return moved ? 1 : 0;                    // a reallocation on the hot path is the failure here
}
