#!/usr/bin/env python3
"""Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 4: a masked step for the simulator (Python version of 04_step_mask.cpp)

Run: python3 04_step_mask.py

step(mask, c, fn) issues one instruction to the warp: active lanes run it, masked lanes are counted as idle.
"""
import sys
from collections.abc import Callable
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


@dataclass
class Counters:                                  # what the hardware would pay; kernels and helpers bump them
    steps: int = 0                               # instructions issued to the warp (one per lockstep step)
    idle_lane_steps: int = 0                     # lane was masked off while the warp ran a step
    mem_transactions: int = 0                    # trips to global memory
    stalls: int = 0                              # steps a warp waited on memory
    # Python ints never wrap, so every count matches the std::uint64_t counters of the C++ run


@dataclass
class Lane:                                      # one SIMT thread of the warp
    tid: int = 0
    active: bool = True


Mask = list[bool]                                # which lanes take the current step, WARP entries
Kernel = Callable[[int, Counters], None]         # kernel(tid, c)


def run_warp(kernel: Kernel, first_tid: int, n_threads: int, c: Counters) -> None:
    for lane in range(WARP):                     # lockstep: same kernel, tid differs per lane
        tid = first_tid + lane
        if tid < n_threads:
            kernel(tid, c)                       # padded lanes past n_threads do nothing
        else:
            c.idle_lane_steps += 1
    c.steps += 1


def run_block(kernel: Kernel, n_threads: int, c: Counters) -> None:
    for first in range(0, n_threads, WARP):      # a block of threads is cut into warps
        run_warp(kernel, first, n_threads, c)


# helper next to the simulator from episode 2: one masked step
def step(m: Mask, c: Counters, fn: Callable[[int], None]) -> None:   # fn(lane)
    for lane in range(WARP):
        if m[lane]:
            fn(lane)                             # active lane runs the step
        else:
            c.idle_lane_steps += 1               # masked lane waits, still paid
    c.steps += 1                                 # one instruction issued
# any(m) of the C++ is Python's builtin any(): does any lane need this side


def print_mask(name: str, m: Mask) -> None:
    bits = " ".join("1" if b else "0" for b in m)
    print(f"  {name} = {bits}")


def main() -> int:
    x = [-3, 5, -1, 7, 2, -6, 4, -2]             # the warp of the slides
    y = [0] * WARP
    all_m: Mask = [True] * WARP                  # "all" in the C++, a Python builtin name
    then_m: Mask = [v < 0 for v in x]
    none: Mask = [False] * WARP

    print(f"one warp, {WARP} lanes, x = -3 5 -1 7 2 -6 4 -2")
    print_mask("all   ", all_m)
    print_mask("then_m", then_m)

    def copy(lane: int) -> None:
        y[lane] = x[lane]

    def negate(lane: int) -> None:
        y[lane] = -x[lane]

    c = Counters()
    step(all_m, c, copy)                         # every lane active
    print(f"step(all):    steps = {c.steps}, idle_lane_steps = {c.idle_lane_steps}")
    step(then_m, c, negate)                      # only the lanes with x < 0
    print(f"step(then_m): steps = {c.steps}, idle_lane_steps = {c.idle_lane_steps}"
          "  (4 lanes waited, the step was still issued)")

    print("y = " + " ".join(str(v) for v in y) + "  (masked lanes kept their old value)")
    print(f"any(then_m) = {int(any(then_m))}, any(none) = {int(any(none))}"
          ": a side nobody took is never issued")

    ok = c.steps == 2 and c.idle_lane_steps == 4 and y[0] == 3 and y[1] == 5 and any(then_m) and not any(none)
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
