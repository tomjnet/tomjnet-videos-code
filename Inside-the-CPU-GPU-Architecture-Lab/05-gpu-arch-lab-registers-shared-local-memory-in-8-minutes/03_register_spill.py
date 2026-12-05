#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 3: registers and register spilling (Python version of 03_register_spill.cpp)

Run: python3 03_register_spill.py

A model of the register file: REGS registers per thread. A kernel with more live values than
registers spills the rest to slow memory, and every use of a spilled value is a store plus a load.
The simulator from episode 2 runs 64 threads and the counter shows the traffic nobody wrote.
REGS = 16 is a parameter of the model, not a fact about any GPU.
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


# ---- the slide (the part that cannot live inside main) ----
REGS = 16                                        # registers per thread, a model


def spilled(live: int) -> int:                   # live values that do not fit
    return live - REGS if live > REGS else 0


def main() -> int:
    uses = 10                                    # how many times the kernel touches each spilled value

    print(f"register file: {REGS} registers per thread, 64 threads, {uses} uses per spilled value\n")
    print("live values  spilled  transactions per thread  transactions, 64 threads")
    for live in (8, 16, 20, 32):
        c = Counters()

        # ---- the slide ----
        # the simulator from episode 2: run_block, Counters
        def kernel(tid: int, cnt: Counters) -> None:   # a spilled value, per use:
            cnt.mem_transactions += 2 * spilled(live) * uses   # store + load

        run_block(kernel, 64, c)                 # all 64 threads pay the same
        # ---- end of the slide ----

        print(f"  {live}\t\t{spilled(live)}\t\t{2 * spilled(live) * uses}\t\t\t{c.mem_transactions}")
    print(f"\nup to {REGS} live values the kernel never leaves its registers;")
    print("past that, every thread pays the spill, and none of it is visible in the source.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
