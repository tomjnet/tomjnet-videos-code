#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 5: bank conflict: lanes that wait in line (Python version of 05_bank_conflict.cpp)

Run: python3 05_bank_conflict.py

On chip memory is built from banks, and one bank serves one access per step. The model puts
neighbouring addresses in different banks (bank = addr % BANKS). A warp issues one load to its 8
lanes: with stride 1 the lanes land on 8 banks, with stride 8 they all land on bank 0 and wait.
BANKS = 8 is a parameter of the model, not a fact about any GPU.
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
BANKS = 8                                        # one bank: one access per step


def main() -> int:
    print(f"one warp of {WARP} lanes, one load each, {BANKS} banks\n")
    print("stride  transactions  deepest queue  stalls")
    for stride in (1, 2, 4, 8):
        c = Counters()

        # ---- the slide ----
        # the simulator from episode 2: run_warp, Counters
        queue = [0] * BANKS                      # lanes waiting on each bank

        def kernel(tid: int, cnt: Counters) -> None:
            addr = tid * stride                  # stride 1: eight banks
            queue[addr % BANKS] += 1             # stride 8: all lanes on bank 0
            cnt.mem_transactions += 1

        run_warp(kernel, 0, WARP, c)             # 8 lanes issue the same load
        deepest = max(queue)
        c.stalls += deepest - 1                  # the warp waits for one lane
        # ---- end of the slide ----

        print(f"  {stride}\t    {c.mem_transactions}\t\t  {deepest}\t\t {c.stalls}")
    print("\nsame kernel, same 8 transactions: only the layout decides whether the warp stalls.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
