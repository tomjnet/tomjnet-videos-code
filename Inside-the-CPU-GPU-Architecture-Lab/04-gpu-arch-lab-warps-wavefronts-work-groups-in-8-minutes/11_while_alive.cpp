// Warps, Wavefronts and Work Groups in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
//
// The imaginary tomjnet.h of the slide, written out: a Topic is a kernel, so the simulator can run it.
#include <cstdint>
#include <iostream>
#include <string>

// the simulator from episode 2 (only the parts this file uses)
constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct Counters {                                // what the hardware would pay; kernels and helpers bump them
    std::uint64_t steps = 0;                     // instructions issued to the warp (one per lockstep step)
    std::uint64_t idle_lane_steps = 0;           // lane was masked off while the warp ran a step
    std::uint64_t mem_transactions = 0;          // trips to global memory
    std::uint64_t stalls = 0;                    // steps a warp waited on memory
};

template <class Kernel>                          // Kernel: void(int tid, Counters&)
void run_warp(Kernel kernel, int first_tid, int n_threads, Counters& c) {
    for (int lane = 0; lane < WARP; ++lane) {    // lockstep: same kernel, tid differs per lane
        int tid = first_tid + lane;
        if (tid < n_threads) kernel(tid, c);     // padded lanes past n_threads do nothing
        else ++c.idle_lane_steps;
    }
    ++c.steps;
}

template <class Kernel>                          // a block of threads is cut into warps
void run_block(Kernel kernel, int n_threads, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) run_warp(kernel, first, n_threads, c);
}

// tomjnet.h
struct Topic {                                   // a kernel: void(int tid, Counters&)
    std::string name;
    void operator()(int tid, Counters&) const {
        if (tid == 0) std::cout << "  thread 0 reports: " << name << "\n";   // the other lanes work quietly
    }
};
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_gpu_topic() {
    static const char* topics[] = {"GPU registers and shared memory", "GPU caches and VRAM",
                                   "GPU scheduling and latency hiding"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    Counters c;
    while (alive()) {
        run_block(next_gpu_topic(), 256, c);     // shared memory
        run_warp(viewer_request(), 0, WARP, c);  // replies in lockstep
        subscribe();                             // stay resident
    }
    std::cout << "c.steps = " << c.steps << ", c.idle_lane_steps = " << c.idle_lane_steps << "\n";
    return 0;
}
