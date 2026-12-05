#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 9: past the plateau: spills (Python version of 09_spill_cost.cpp)

Run: python3 09_spill_cost.py

Forcing the particle step of slide 7 from 50 to 100 percent occupancy: the register file is shared
by twice as many threads, six values per thread no longer fit and spill to memory. The simulator
from episode 2 (unchanged) counts one store and one load per spilled value, per thread, per step of
the kernel. Real compilers and drivers decide spills differently; the direction is the same.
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


# ---- the slide ----
# the simulator from episode 2: run_block and Counters
def one_step(regs_needed: int, regs_given: int, threads: int) -> Counters:
    spilled = max(0, regs_needed - regs_given)
    c = Counters()

    def kernel(tid: int, k: Counters) -> None:   # same kernel, every tid
        k.mem_transactions += 2 * spilled        # one store, one load

    run_block(kernel, threads, c)
    return c
# 384 threads, 16 registers each: 0 spills, 0 extra transactions
# 768 threads, 10 registers each: 6 spills, 9216 transactions
# ---- end of the slide ----


def report(label: str, regs_needed: int, registers: int, threads: int, max_threads: int) -> int:
    regs_given = min(regs_needed, registers // threads)   # integer division, as in C++
    c = one_step(regs_needed, regs_given, threads)
    print(label)
    print(f"  resident threads           : {threads} of {max_threads} (occupancy "
          f"{100 * threads // max_threads}%)")
    print(f"  registers per thread       : {regs_given} of {regs_needed} needed, "
          f"{regs_needed - regs_given} values spill")
    print(f"  warps issued (c.steps)     : {c.steps}, idle lane steps: {c.idle_lane_steps}")
    print(f"  extra memory transactions  : {c.mem_transactions} per step of the kernel")
    return c.mem_transactions


def main() -> int:
    registers, max_threads, regs_needed = 7680, 768, 16   # SmLimits and the particle step

    at_50 = report("particle step at the occupancy its registers allow", regs_needed, registers, 384, max_threads)
    at_100 = report("particle step forced to every warp slot", regs_needed, registers, 768, max_threads)

    print("\nslide 8 said 50% already keeps the execution units busy, so the extra 384 threads add no")
    print(f"throughput, and each of the {at_100} transactions is one more stall on a memory path that the")
    print("whole SM shares. Occupancy is a diagnosis, not a score.")

    ok = at_50 == 0 and at_100 == 9216
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
