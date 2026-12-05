#!/usr/bin/env python3
"""GPU Cores, SMs and Compute Units in 8 Minutes - slide 9: threads land on the compute block (Python version of 09_warp_on_block.cpp)

Run: python3 09_warp_on_block.py

The simulator from episode 2 (unchanged) runs 100 threads; the counters say how many warps were
issued and how many padded lanes did nothing. The model of the compute block then says how many of
those warps its execution units can run at the same time. Counts are model parameters.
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
    N = 100
    inp = [i + 1 for i in range(N)]              # "in" is a Python keyword
    out = [0] * N
    units = 64                                   # execution units of one compute block (slide 7)

    # ---- the slide ----
    # the simulator from episode 2: run_warp, run_block, Counters
    c = Counters()

    def kernel(tid: int, c: Counters) -> None:
        out[tid] = 2 * inp[tid]

    run_block(kernel, 100, c)                    # 100 threads, warps of WARP = 8

    warps = c.steps                              # 13 warps issued
    lanes = warps * WARP                         # 104 lanes, 100 used
    at_once = units // WARP                      # 64 units: 8 warps
    rounds = (warps + at_once - 1) // at_once    # 2 rounds on one block (integer ceiling, as in the C++)
    # c.idle_lane_steps == 4: padded lanes hold a unit, compute nothing
    # ---- end of the slide ----

    correct = all(out[i] == 2 * inp[i] for i in range(N))

    print(f"threads asked for        : {N}")
    print(f"warps issued (c.steps)   : {warps}")
    print(f"lanes, one unit each     : {lanes}")
    print(f"idle lane steps (padding): {c.idle_lane_steps}")
    print(f"execution units in block : {units}")
    print(f"warps running at once    : {at_once}")
    print(f"rounds on one block      : {rounds}")
    print(f"memory transactions, stalls (not modelled yet): {c.mem_transactions}, {c.stalls}")
    print(f"kernel result            : {'every out[tid] == 2 * in[tid]' if correct else 'WRONG'}")

    for threads in [96, 100, 128]:              # a multiple of the warp width wastes no units
        k = Counters()
        run_block(lambda tid, c: None, threads, k)
        print(f"  {threads} threads: {k.steps} warps, {k.idle_lane_steps} padded lanes")

    ok = correct and warps == 13 and lanes == 104 and c.idle_lane_steps == 4 and rounds == 2
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
