#!/usr/bin/env python3
"""SIMD, SIMT and Parallel Execution in 7 Minutes - slide 7: eight lanes, one kernel (Python version of 07_eight_lanes.cpp)

Run: python3 07_eight_lanes.py

Eight lanes run the same kernel on different data. The instruction trace is printed once, because the warp
is issued each instruction one time, and the data of the eight lanes is printed side by side.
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


# helper of this episode, next to the simulator: one instruction, taken by the active lanes only
def step(mask: Mask, c: Counters, fn: Callable[[int], None]) -> None:
    for lane in range(WARP):
        if mask[lane]:
            fn(lane)
        else:
            c.idle_lane_steps += 1
    c.steps += 1


def print_lanes(instruction: str, values: list[int]) -> None:
    print(f"  {instruction:<16}" + "".join(f"{v:5}" for v in values))


def main() -> int:
    a = [1, 2, 3, 4, 5, 6, 7, 8]
    b = [8, 7, 6, 5, 4, 3, 2, 1]
    out = [0] * WARP

    # one kernel, written as scalar code: tid picks the data
    def kernel(tid: int, c: Counters) -> None:
        out[tid] = 2 * a[tid] + b[tid]           # same instruction, own lane

    c = Counters()
    run_warp(kernel, 0, WARP, c)                 # 8 lanes, 1 issued step
    # trace, printed once: load a, load b, mul, add, store
    # out = 10 11 12 13 14 15 16 17, c.steps = 1, idle lanes = 0

    print("run_warp(kernel, 0, WARP, c)")
    print_lanes("out[tid]", out)
    print(f"  c.steps = {c.steps}, c.idle_lane_steps = {c.idle_lane_steps}\n")

    # The same kernel one instruction at a time. Every lane has its own registers r0 and r1; the name of the
    # instruction is printed once, the register of the eight lanes side by side.
    r0 = [0] * WARP
    r1 = [0] * WARP
    traced = [0] * WARP
    all_lanes: Mask = [True] * WARP
    trace = Counters()

    def load_a(lane: int) -> None:
        r0[lane] = a[lane]

    def load_b(lane: int) -> None:
        r1[lane] = b[lane]

    def mul_by_2(lane: int) -> None:
        r0[lane] = 2 * r0[lane]

    def add(lane: int) -> None:
        r0[lane] = r0[lane] + r1[lane]

    def store(lane: int) -> None:
        traced[lane] = r0[lane]

    print(f"instruction trace (issued once)   lane 0 to lane {WARP - 1}")
    step(all_lanes, trace, load_a)
    print_lanes("load a[tid]", r0)
    step(all_lanes, trace, load_b)
    print_lanes("load b[tid]", r1)
    step(all_lanes, trace, mul_by_2)
    print_lanes("mul by 2", r0)
    step(all_lanes, trace, add)
    print_lanes("add", r0)
    step(all_lanes, trace, store)
    print_lanes("store out[tid]", traced)

    print(f"\n{trace.steps} instructions issued, {trace.steps * WARP} lane steps executed, "
          f"{trace.idle_lane_steps} idle: nobody wrote vector code")
    if traced != out:
        print("error: the traced lanes differ from the kernel result")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
