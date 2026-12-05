// Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 7: aos against soa, counted
// Build: make 07_aos_vs_soa
//
// The same kernel reads x, y and z of particle tid from two layouts. Lockstep issues the load of one field
// to all 8 lanes at once, so what matters is the distance between the same field of neighbouring particles.
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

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

// the coalescer of slide 5
constexpr std::uint64_t BURST = 64;    // most bytes in one transaction
struct Load { std::uint64_t addr, bytes; };
// the loads one instruction issued, in lane order, become trips
std::uint64_t coalesce(const std::vector<Load>& step) {
    std::uint64_t trips = 0, end = 0, limit = 0;
    for (const Load& l : step) {
        bool joins = trips && l.addr == end && end < limit;
        if (!joins) { ++trips; limit = (l.addr / BURST + 1) * BURST; }
        end = l.addr + l.bytes;        // the next lane must start here
    }
    return trips;                      // 8 lanes: 1 at best, 8 at worst
}

struct Bus {                                     // what one warp asked of memory, grouped by instruction
    std::vector<std::vector<Load>> steps;        // steps[k]: the k-th load of every lane, in lane order
    int cur_tid = -1;                            // the lane that is issuing loads right now
    std::size_t k = 0;                           // which load instruction of the kernel comes next
    std::uint64_t loads = 0;                     // every load, coalesced or not
};

static void load(Bus& b, int tid, std::uint64_t addr, std::uint64_t bytes) {
    if (tid != b.cur_tid) { b.cur_tid = tid; b.k = 0; }      // a new lane starts again at its first load
    if (b.k == b.steps.size()) b.steps.emplace_back();
    b.steps[b.k++].push_back(Load{addr, bytes});
    ++b.loads;
}

template <class Kernel>                          // run_block of the simulator, plus the coalescer after every warp
void run_coalesced(Kernel kernel, int n_threads, Bus& bus, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) {
        run_warp(kernel, first, n_threads, c);
        for (const std::vector<Load>& step : bus.steps) c.mem_transactions += coalesce(step);
        bus.steps.clear();                       // the next warp issues its own instructions
        bus.cur_tid = -1;
    }
}

static std::uint64_t take(Bus& bus, Counters& c, const char* name) {   // print one run, then reset the counters
    std::uint64_t trips = c.mem_transactions;
    std::cout << "  " << std::left << std::setw(26) << name << std::right << std::setw(4) << bus.loads << " loads"
              << std::setw(5) << trips << " transactions\n";
    bus.loads = 0;
    c = Counters{};
    return trips;
}

constexpr std::uint64_t X = 0, Y = 128, Z = 256, M = 384;    // SoA: base address of each array of 32 floats

int main() {
    Bus bus;
    Counters c;

    struct Particle { float x, y, z, mass; };    // AoS: 16 bytes each
    auto aos = [&](int tid, Counters&) {         // a field: 16 bytes apart
        load(bus, tid, 16 * tid + 0, 4);         // p[tid].x
        load(bus, tid, 16 * tid + 4, 4);         // p[tid].y
        load(bus, tid, 16 * tid + 8, 4);         // p[tid].z
    };
    auto soa = [&](int tid, Counters&) {         // SoA: three float arrays
        load(bus, tid, X + 4 * tid, 4);          // x[tid]
        load(bus, tid, Y + 4 * tid, 4);          // y[tid]
        load(bus, tid, Z + 4 * tid, 4);          // z[tid]
    };
    // 32 threads, 96 loads each: AoS 96 transactions, SoA 12

    static_assert(sizeof(Particle) == 16, "the model addresses assume four floats of 4 bytes");
    std::cout << "sizeof(Particle) = " << sizeof(Particle) << ", offsetof y = " << offsetof(Particle, y)
              << ", offsetof z = " << offsetof(Particle, z) << "\n";
    std::cout << "32 threads read x, y and z: 3 load instructions per thread\n";
    run_coalesced(aos, 32, bus, c);
    std::uint64_t t_aos = take(bus, c, "AoS p[tid].x .y .z");
    run_coalesced(soa, 32, bus, c);
    std::uint64_t t_soa = take(bus, c, "SoA x[tid] y[tid] z[tid]");
    std::cout << "the same 384 bytes: " << t_aos / t_soa << " times the trips, about " << (t_aos - t_soa) * 100
              << " ns more waiting at a typical 100 ns per trip\n\n";

    std::cout << "fields read per thread: AoS never coalesces, even when the kernel reads the whole struct\n";
    const std::uint64_t soa_base[] = {X, Y, Z, M};
    bool ok = true;
    for (int fields = 1; fields <= 4; ++fields) {
        auto aos_n = [&](int tid, Counters&) {
            for (int f = 0; f < fields; ++f) load(bus, tid, 16 * tid + 4 * f, 4);
        };
        auto soa_n = [&](int tid, Counters&) {
            for (int f = 0; f < fields; ++f) load(bus, tid, soa_base[f] + 4 * tid, 4);
        };
        run_coalesced(aos_n, 32, bus, c);
        std::string n = std::to_string(fields) + (fields == 1 ? " field" : " fields");
        std::uint64_t a = take(bus, c, ("AoS, " + n).c_str());
        run_coalesced(soa_n, 32, bus, c);
        std::uint64_t s = take(bus, c, ("SoA, " + n).c_str());
        ok = ok && a == 32u * static_cast<unsigned>(fields) && s == 4u * static_cast<unsigned>(fields);
    }
    std::cout << "a single thread that reads its whole struct is contiguous; a warp is not a single thread\n";

    ok = ok && t_aos == 96 && t_soa == 12;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
