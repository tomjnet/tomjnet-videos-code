#!/usr/bin/env python3
"""SIMD, SIMT and Parallel Execution in 7 Minutes - slide 6: the simulator: one warp in lockstep (Python version of 06_simulator_run_warp.cpp)

Run: python3 06_simulator_run_warp.py

The slide shows Lane, Mask and run_warp. This program runs the last, padded warp of a block of 20 threads
and prints its lanes and its active mask next to what run_warp counted.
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
    n_threads = 20                               # the work: threads 0 to 19
    first_tid = 16                               # third warp of the block: lanes hold tid 16 to 23

    # the same picture run_warp has in its head: one Lane per slot, and the active mask of the step
    lanes = [Lane(tid=first_tid + lane) for lane in range(WARP)]
    for lane in lanes:
        lane.active = lane.tid < n_threads
    mask: Mask = [lane.active for lane in lanes]

    c = Counters()
    ran = [False] * WARP

    def kernel(tid: int, c: Counters) -> None:
        ran[tid - first_tid] = True

    run_warp(kernel, first_tid, n_threads, c)

    print(f"warp with first_tid = {first_tid}, n_threads = {n_threads}")
    print("lane         " + "".join(f"{lane}\t" for lane in range(WARP)))
    print("tid          " + "".join(f"{lane.tid}\t" for lane in lanes))
    print("active mask  " + "".join(f"{1 if bit else 0}\t" for bit in mask))
    print("kernel ran   " + "".join(("run" if r else "idle") + "\t" for r in ran))
    print()

    masked_off = 0
    for lane in range(WARP):
        if not mask[lane]:
            masked_off += 1
        if mask[lane] != ran[lane]:
            print(f"error: lane {lane} disagrees with the active mask")
            return 1
    print(f"c.steps = {c.steps} (the warp was issued one step)")
    print(f"c.idle_lane_steps = {c.idle_lane_steps}, lanes masked off = {masked_off}")
    print(f"the loop is sequential because this is a model: read it as all {WARP} lanes at once")
    return 0 if c.idle_lane_steps == masked_off else 1


if __name__ == "__main__":
    sys.exit(main())
