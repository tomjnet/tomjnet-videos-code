#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 8: how much occupancy is enough (Python version of 08_enough_to_hide.cpp)

Run: python3 08_enough_to_hide.py

The formula of the slide, then a small event simulation in the style of episode 7 that confirms it:
warps compute for a few steps on the execution units, then wait on memory, and the scheduler swaps
in a ready resident warp whenever a unit group is free. Utilization ramps up to the needed number of
resident warps and then stays flat. Steps are illustrative model parameters, not measurements.
"""
import sys
from dataclasses import dataclass


# ---- the slide ----
# from episode 7: a warp computes, then waits on memory
def warps_to_hide(running: int, compute_steps: int, wait_steps: int) -> int:
    cycle = compute_steps + wait_steps
    return running * ((cycle + compute_steps - 1) // compute_steps)   # integer ceiling, as in C++


def utilization(resident: int, needed: int) -> float:
    return 1.0 if resident >= needed else resident / needed
# 8 warps run at once, 2 steps of compute, 10 of wait: 48 needed
# 32 resident: 67 percent busy; 48: 100; 64 or 96: still 100
# ---- end of the slide ----


@dataclass
class WarpState:
    on_units: bool = False
    compute_left: int = 0
    wait_left: int = 0


def simulate(resident: int, running: int, compute_steps: int, wait_steps: int, steps: int) -> float:
    """Plays `steps` scheduler steps with `resident` warps and returns the busy share of the unit groups."""
    warps = [WarpState(compute_left=compute_steps) for _ in range(resident)]
    busy = 0
    for _ in range(steps):
        on_units = sum(1 for w in warps if w.on_units)
        for w in warps:                              # swap ready warps into the free unit groups
            if on_units == running:
                break
            if not w.on_units and w.wait_left == 0:
                w.on_units = True
                on_units += 1
        for w in warps:
            if w.on_units:
                busy += 1
                w.compute_left -= 1
                if w.compute_left == 0:              # out of data: leave the units, wait on memory
                    w.on_units = False
                    w.compute_left = compute_steps
                    w.wait_left = wait_steps
            elif w.wait_left > 0:
                w.wait_left -= 1                     # the stall is still there, it is only hidden
    return busy / (running * steps)


def main() -> int:
    running, compute_steps, wait_steps, max_warps = 8, 2, 10, 96
    needed = warps_to_hide(running, compute_steps, wait_steps)

    print(f"{running} warps run at once, {compute_steps} steps of compute, {wait_steps} of wait")
    print(f"resident warps needed to hide the stalls: {needed} of {max_warps}"
          f" warp slots = {100 * needed // max_warps}% occupancy\n")
    print("  resident  occupancy  formula  simulated   kernel of slide 7")

    rows = [(16, ""), (32, "tiled stencil (shared memory)"), (48, "particle step (registers)"),
            (64, "saxpy (block size)"), (96, "every warp slot full")]
    ok = needed == 48
    for resident_warps, who in rows:
        formula = utilization(resident_warps, needed)
        simulated = simulate(resident_warps, running, compute_steps, wait_steps, 1200)
        print(f"  {resident_warps:>8}{100 * resident_warps // max_warps:>10}%"
              f"{100.0 * formula:>8.0f}%{100.0 * simulated:>10.0f}%   {who}")
        diff = formula - simulated
        if diff < -0.05 or diff > 0.05:              # the simulation must agree with the formula
            ok = False

    print(f"\na ramp, then a plateau: past {needed} resident warps the units are already busy.")
    print(f"each warp still waits {wait_steps} steps per cycle: the latency is hidden, not reduced.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
