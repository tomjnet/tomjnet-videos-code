#!/usr/bin/env python3
"""Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 5: the branch as the warp runs it (Python version of 05_branch_warp.cpp)

Run: python3 05_branch_warp.py

One warp, one data dependent if: the compare step, then the heavy side under then_m, then the light side
under else_m. A warp that diverges pays 1 + 4 + 2 steps; a warp that agrees pays 1 + 4 or 1 + 2.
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


THEN_STEPS = 4                                   # the heavy side is four instructions long in the model
ELSE_STEPS = 2                                   # the light side is two


def heavy_op(v: int) -> int:                     # mul, add, mul, sub
    return (v * v + 3) * v - 1


def light_op(v: int) -> int:                     # mul, add
    return 2 * v + 1


x: list[int] = []                                # the data of the block and its results
y: list[int] = []


# kernel as the programmer writes it: if (x[tid] < 0) y = heavy(x); else y = light(x);
# The model repeats the write on every step of a side: each step stands for one instruction of that side.
def branch_warp(first: int, n: int, c: Counters) -> None:
    then_m: Mask = [False] * WARP
    else_m: Mask = [False] * WARP

    def compare(tid: int, c: Counters) -> None:
        then_m[tid - first] = x[tid] < 0         # the branch mask
        else_m[tid - first] = x[tid] >= 0

    def heavy(lane: int) -> None:
        y[first + lane] = heavy_op(x[first + lane])

    def light(lane: int) -> None:
        y[first + lane] = light_op(x[first + lane])

    run_warp(compare, first, n, c)               # 1 step: the compare
    if any(then_m):                              # THEN_STEPS = 4
        for _ in range(THEN_STEPS):
            step(then_m, c, heavy)
    if any(else_m):                              # ELSE_STEPS = 2
        for _ in range(ELSE_STEPS):
            step(else_m, c, light)
    # reconverge: all 8 lanes


def run_case(name: str, data: list[int], want_steps: int, want_idle: int) -> bool:
    global x, y
    x = list(data)
    y = [0] * len(x)
    c = Counters()
    branch_warp(0, len(x), c)
    # the masked run must equal the plain scalar if
    same = all(y[i] == (heavy_op(v) if v < 0 else light_op(v)) for i, v in enumerate(x))
    print(name)
    print("  x = " + " ".join(str(v) for v in x))
    print("  y = " + " ".join(str(v) for v in y))
    verdict = ", results match the scalar if" if same else ", RESULTS DIFFER"
    print(f"  steps = {c.steps}, idle_lane_steps = {c.idle_lane_steps}{verdict}")
    return same and c.steps == want_steps and c.idle_lane_steps == want_idle


def main() -> int:
    ok = True
    ok = run_case("divergent warp: 4 lanes take each side, 1 + 4 + 2 steps",
                  [-3, 5, -1, 7, 2, -6, 4, -2], 7, 24) and ok
    ok = run_case("all lanes negative: only the heavy side is issued, 1 + 4 steps",
                  [-3, -5, -1, -7, -2, -6, -4, -2], 5, 0) and ok
    ok = run_case("no lane negative: only the light side is issued, 1 + 2 steps",
                  [3, 5, 1, 7, 2, 6, 4, 2], 3, 0) and ok
    ok = run_case("one lane disagrees: the warp still pays both sides",
                  [3, 5, 1, -7, 2, 6, 4, 2], 7, 30) and ok
    print("cost of a divergent branch = then + else, not the larger side")
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
