#!/usr/bin/env python3
"""SIMD, SIMT and Parallel Execution in 7 Minutes - slide 5: the simulator: counters and blocks (Python version of 05_simulator_counters.cpp)

Run: python3 05_simulator_counters.py

The slide shows WARP, Counters and run_block. Below is the whole simulator of the lab, in the order every
later episode pastes it (run_warp has to be defined before run_block calls it).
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


def main() -> int:
    print(f"WARP = {WARP} lanes per warp: a parameter of the model, not a vendor fact\n")

    # run_block cuts a block of threads into warps: watch the two counters this episode uses
    blocks = [1, 8, 16, 20, 100, 1024]
    print("n_threads  warps (steps)  idle_lane_steps  kernel calls")
    for n_threads in blocks:
        c = Counters()
        calls = 0

        def kernel(tid: int, c: Counters) -> None:     # does no work: we only count
            nonlocal calls
            calls += 1

        run_block(kernel, n_threads, c)
        print(f"  {n_threads}\t\t{c.steps}\t\t{c.idle_lane_steps}\t\t{calls}")
        if calls != n_threads:
            print("error: every thread must run the kernel exactly once")
            return 1
        if c.steps * WARP != calls + c.idle_lane_steps:
            print("error: issued lane steps must equal useful plus idle lane steps")
            return 1

    fresh = Counters()
    print("\nthe other two counters wake up in the memory episodes: mem_transactions = "
          f"{fresh.mem_transactions}, stalls = {fresh.stalls}")
    print("steps x WARP = kernel calls + idle_lane_steps held for every block size above")
    return 0


if __name__ == "__main__":
    sys.exit(main())
