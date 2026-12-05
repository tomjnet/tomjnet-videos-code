#!/usr/bin/env python3
"""Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 7: predication: arithmetic instead of a branch (Python version of 07_predication.cpp)

Run: python3 07_predication.py

A short if (clamp negative values to zero) as a masked branch, then branch free: the compare becomes a
number and every lane runs every step. The last lines show why predicating long sides gains nothing.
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


class Mt19937:
    """std::mt19937 written out: Python's random module seeds the same engine differently,
    so the C++ values need the reference seeding. Every value matches the C++ run."""

    def __init__(self, seed: int) -> None:
        self.mt = [0] * 624
        self.mt[0] = seed & 0xFFFFFFFF
        for i in range(1, 624):
            prev = self.mt[i - 1]
            self.mt[i] = (1812433253 * (prev ^ (prev >> 30)) + i) & 0xFFFFFFFF
        self.index = 624

    def _twist(self) -> None:
        for i in range(624):
            y = (self.mt[i] & 0x80000000) | (self.mt[(i + 1) % 624] & 0x7FFFFFFF)
            v = self.mt[(i + 397) % 624] ^ (y >> 1)
            if y & 1:
                v ^= 0x9908B0DF
            self.mt[i] = v
        self.index = 0

    def __call__(self) -> int:                   # rng() in the C++: the next 32 bit value
        if self.index >= 624:
            self._twist()
        y = self.mt[self.index]
        self.index += 1
        y ^= y >> 11
        y ^= (y << 7) & 0x9D2C5680
        y ^= (y << 15) & 0xEFC60000
        y ^= y >> 18
        return y & 0xFFFFFFFF


N = 512                                          # threads in the block: 64 warps
x = [0] * N
y = [0] * N
keep = [0] * N


# if (x[tid] < 0) y[tid] = 0; else y[tid] = x[tid];   as the warp runs it: both sides are one step long
def clamp_warp(first: int, n: int, c: Counters) -> None:
    then_m: Mask = [False] * WARP
    else_m: Mask = [False] * WARP

    def compare(tid: int, c: Counters) -> None:
        then_m[tid - first] = x[tid] < 0
        else_m[tid - first] = x[tid] >= 0

    def to_zero(lane: int) -> None:
        y[first + lane] = 0

    def copy(lane: int) -> None:
        y[first + lane] = x[first + lane]

    run_warp(compare, first, n, c)               # 1 step: the compare
    if any(then_m):
        step(then_m, c, to_zero)
    if any(else_m):
        step(else_m, c, copy)


def cmp(tid: int, c: Counters) -> None:          # predication: the compare becomes a number, every lane runs it
    keep[tid] = int(x[tid] >= 0)


def mul(tid: int, c: Counters) -> None:
    y[tid] = x[tid] * keep[tid]


def one_step(tid: int, c: Counters) -> None:     # one instruction of a side, run by every lane
    pass


def main() -> int:
    rng = Mt19937(42)                            # the same 512 values as 06_random_vs_sorted
    for i in range(N):
        x[i] = rng() % 199 - 99

    # if (x[tid] < 0) y[tid] = 0; else y[tid] = x[tid];    short sides
    br, pr = Counters(), Counters()
    for f in range(0, N, WARP):
        clamp_warp(f, N, br)                     # masks
    y_branch = list(y)
    y[:] = [-1] * N
    run_block(cmp, N, pr)                        # 1 step per warp, no mask
    run_block(mul, N, pr)                        # 1 step per warp, no mask
    # branch:     192 steps, 512 idle lane steps on random data
    # predicated: 128 steps,   0 idle lane steps on any data

    print(f"clamp to zero, {N} threads, random order")
    print(f"  branch:     steps = {br.steps}, idle_lane_steps = {br.idle_lane_steps}")
    print(f"  predicated: steps = {pr.steps}, idle_lane_steps = {pr.idle_lane_steps}")
    same = y == y_branch
    print(f"  same y from both versions: {'yes' if same else 'NO'}")

    pr_sorted = Counters()                       # predication does not care about the order of the data
    x.sort()
    run_block(cmp, N, pr_sorted)
    run_block(mul, N, pr_sorted)
    print(f"  predicated, sorted data: steps = {pr_sorted.steps}, idle_lane_steps = "
          f"{pr_sorted.idle_lane_steps} (unchanged)\n")

    # The honest warning of the slide: sides of 4 and 2 steps, predicated. Every lane computes both sides
    # and a last step selects one result, so the warp pays 1 + 4 + 2 + 1 steps on any data.
    long_pr = Counters()
    for _ in range(1 + 4 + 2 + 1):
        run_block(one_step, N, long_pr)
    print(f"long sides (4 and 2 steps), predicated: steps = {long_pr.steps}, idle_lane_steps = "
          f"{long_pr.idle_lane_steps}")
    print("the divergent branch of 06_random_vs_sorted paid 448 steps: no gain, the waste only moved")
    print("from idle lanes to results that are computed and thrown away")

    ok = (same and br.steps == 192 and br.idle_lane_steps == 512 and pr.steps == 128 and pr.idle_lane_steps == 0
          and pr_sorted.steps == 128 and long_pr.steps == 512)
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
