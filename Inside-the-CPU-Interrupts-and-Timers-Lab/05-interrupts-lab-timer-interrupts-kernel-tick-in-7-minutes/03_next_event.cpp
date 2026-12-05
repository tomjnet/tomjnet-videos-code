// Timer Interrupts and the Kernel Tick in 7 Minutes - slide 3: one shot timers: hrtimers and the timer wheel
// Build: make 03_next_event
//
// A portable model, not kernel code: a queue of timers served two ways.
//   periodic: an interrupt every tick, whether a timer is due or not
//   one shot: the hardware is programmed for the next expiry only
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

// One shot mode: program the hardware for the NEXT expiry only
struct Timer { std::uint64_t expires_ns; const char* what; };

static bool by_expiry(const Timer& a, const Timer& b) { return a.expires_ns < b.expires_ns; }

static std::uint64_t next_event(std::vector<Timer>& q, std::uint64_t now) {
    std::sort(q.begin(), q.end(), by_expiry);  // kernel: rbtree
    while (!q.empty() && q.front().expires_ns <= now) {
        std::cout << "  fire " << q.front().what << '\n';
        q.erase(q.begin());                    // handler ran: gone
    }
    return q.empty() ? 0 : q.front().expires_ns;  // 0: no interrupt
}

static std::vector<Timer> make_timers() {
    return {
        {7'300'000, "nanosleep of thread A (7.3 ms)"},
        {50'000, "nanosleep of thread B (50 us)"},
        {12'000'000, "timerfd of the event loop (12 ms)"},
    };
}

int main() {
    const std::uint64_t window_ns = 20'000'000;  // 20 ms of simulated time
    const std::uint64_t tick_ns = 4'000'000;     // CONFIG_HZ=250: one tick every 4 ms

    // Periodic: the timer fires every tick and timers are only checked then.
    std::cout << "periodic tick, CONFIG_HZ=250, 20 ms window\n";
    std::vector<Timer> q = make_timers();
    int periodic_irqs = 0;
    std::uint64_t worst_late_ns = 0;
    for (std::uint64_t now = tick_ns; now <= window_ns; now += tick_ns) {
        ++periodic_irqs;
        for (const Timer& t : q) {
            if (t.expires_ns <= now) worst_late_ns = std::max(worst_late_ns, now - t.expires_ns);
        }
        std::cout << " tick at " << now / 1000 << " us\n";
        next_event(q, now);
    }
    std::cout << " interrupts: " << periodic_irqs << ", worst timer lateness: " << worst_late_ns / 1000
              << " us (a 50 us sleep waits for the next tick)\n\n";

    // One shot: ask for the next deadline, jump there, fire, ask again.
    std::cout << "one shot hrtimers, same three timers\n";
    q = make_timers();
    int oneshot_irqs = 0;
    std::uint64_t now = 0;
    for (std::uint64_t next = next_event(q, now); next != 0 && next <= window_ns; next = next_event(q, now)) {
        now = next;  // the hardware fires exactly at the programmed expiry
        ++oneshot_irqs;
        std::cout << " interrupt at " << now / 1000 << " us\n";
    }
    std::cout << " interrupts: " << oneshot_irqs << ", lateness: 0 us in the model, queue empty: next_event returns "
              << next_event(q, now) << " (no interrupt armed)\n\n";

    std::cout << "periodic " << periodic_irqs << " interrupts against one shot " << oneshot_irqs
              << ": fewer interruptions and exact expiry.\n"
              << "On a real kernel the tick itself is one more hrtimer in this queue.\n";
    return 0;
}
