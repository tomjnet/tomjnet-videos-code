#!/usr/bin/env python3
"""SIMD, SIMT and Parallel Execution in 7 Minutes - slide 8: lane utilization, and what comes next (Python version of 08_lane_utilization.cpp)

Run: python3 08_lane_utilization.py

20 threads in warps of 8: the last warp is padded. Lane utilization is useful lane steps over issued ones.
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


def utilization(n_threads: int) -> float:       # the slide's arithmetic for any block size
    c = Counters()
    run_block(lambda tid, c: None, n_threads, c)
    lanes = c.steps * WARP
    return (lanes - c.idle_lane_steps) / lanes


def main() -> int:
    inp = [i + 1 for i in range(20)]            # "in" is a Python keyword
    out = [0] * 20

    def kernel(tid: int, c: Counters) -> None:
        out[tid] = inp[tid] * inp[tid]

    c = Counters()
    run_block(kernel, 20, c)                     # 20 threads: 3 warps of 8
    # c.steps = 3, c.idle_lane_steps = 4: the last warp is padded
    lanes = c.steps * WARP                       # 24 lane steps issued (integers here, doubles in the C++)
    used = lanes - c.idle_lane_steps
    # lane utilization = used / lanes = 20 / 24, about 83 percent

    print("run_block(kernel, 20, c)")
    print(f"  c.steps = {c.steps}, c.idle_lane_steps = {c.idle_lane_steps}")
    print(f"  lane steps issued = {lanes}, useful = {used}")
    print(f"  lane utilization = {100.0 * used / lanes:.1f} percent")
    print(f"  out[19] = {out[19]} (every thread squared its own element)\n")

    print("n_threads  lane utilization")
    for n in [1, 5, 8, 20, 100, 1000, 1024]:
        print(f"{n:8}{100.0 * utilization(n):14.1f} percent")
    print("padding costs the most on small blocks; a multiple of WARP wastes no lane")

    ok = c.steps == 3 and c.idle_lane_steps == 4 and out[19] == 400
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
