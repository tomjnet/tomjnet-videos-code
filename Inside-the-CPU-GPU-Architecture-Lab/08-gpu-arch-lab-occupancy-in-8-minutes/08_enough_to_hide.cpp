// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 8: how much occupancy is enough
// Build: make 08_enough_to_hide
//
// The formula of the slide, then a small event simulation in the style of episode 7 that confirms it:
// warps compute for a few steps on the execution units, then wait on memory, and the scheduler swaps
// in a ready resident warp whenever a unit group is free. Utilization ramps up to the needed number of
// resident warps and then stays flat. Steps are illustrative model parameters, not measurements.
#include <iomanip>
#include <iostream>
#include <vector>

// ---- the slide ----
// from episode 7: a warp computes, then waits on memory
int warps_to_hide(int running, int compute_steps, int wait_steps) {
    int cycle = compute_steps + wait_steps;
    return running * ((cycle + compute_steps - 1) / compute_steps);
}
double utilization(int resident, int needed) {
    return resident >= needed ? 1.0 : double(resident) / needed;
}
// 8 warps run at once, 2 steps of compute, 10 of wait: 48 needed
// 32 resident: 67 percent busy; 48: 100; 64 or 96: still 100
// ---- end of the slide ----

struct WarpState { bool on_units = false; int compute_left = 0; int wait_left = 0; };

// plays `steps` scheduler steps with `resident` warps and returns the busy share of the unit groups
static double simulate(int resident, int running, int compute_steps, int wait_steps, int steps) {
    std::vector<WarpState> warps(static_cast<std::size_t>(resident));
    for (WarpState& w : warps) w.compute_left = compute_steps;
    long long busy = 0;
    for (int s = 0; s < steps; ++s) {
        int on_units = 0;
        for (const WarpState& w : warps) on_units += w.on_units ? 1 : 0;
        for (WarpState& w : warps) {                 // swap ready warps into the free unit groups
            if (on_units == running) break;
            if (!w.on_units && w.wait_left == 0) { w.on_units = true; ++on_units; }
        }
        for (WarpState& w : warps) {
            if (w.on_units) {
                ++busy;
                if (--w.compute_left == 0) {         // out of data: leave the units, wait on memory
                    w.on_units = false;
                    w.compute_left = compute_steps;
                    w.wait_left = wait_steps;
                }
            } else if (w.wait_left > 0) {
                --w.wait_left;                       // the stall is still there, it is only hidden
            }
        }
    }
    return static_cast<double>(busy) / (static_cast<double>(running) * steps);
}

int main() {
    const int running = 8, compute_steps = 2, wait_steps = 10, max_warps = 96;
    int needed = warps_to_hide(running, compute_steps, wait_steps);

    std::cout << running << " warps run at once, " << compute_steps << " steps of compute, " << wait_steps << " of wait\n";
    std::cout << "resident warps needed to hide the stalls: " << needed << " of " << max_warps
              << " warp slots = " << 100 * needed / max_warps << "% occupancy\n\n";
    std::cout << "  resident  occupancy  formula  simulated   kernel of slide 7\n";

    struct Row { int resident; const char* who; };
    const Row rows[] = {{16, ""}, {32, "tiled stencil (shared memory)"}, {48, "particle step (registers)"},
                        {64, "saxpy (block size)"}, {96, "every warp slot full"}};
    bool ok = needed == 48;
    std::cout << std::fixed << std::setprecision(0);
    for (const Row& row : rows) {
        double formula = utilization(row.resident, needed);
        double simulated = simulate(row.resident, running, compute_steps, wait_steps, 1200);
        std::cout << "  " << std::setw(8) << row.resident << std::setw(10) << 100 * row.resident / max_warps << "%"
                  << std::setw(8) << 100.0 * formula << "%" << std::setw(10) << 100.0 * simulated << "%   " << row.who << "\n";
        double diff = formula - simulated;
        if (diff < -0.05 || diff > 0.05) ok = false; // the simulation must agree with the formula
    }

    std::cout << "\na ramp, then a plateau: past " << needed << " resident warps the units are already busy.\n";
    std::cout << "each warp still waits " << wait_steps << " steps per cycle: the latency is hidden, not reduced.\n";
    return ok ? 0 : 1;
}
