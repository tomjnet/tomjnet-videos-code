#!/usr/bin/env python3
"""Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 6: random data against sorted data (Python version of 06_random_vs_sorted.cpp)

Run: python3 06_random_vs_sorted.py

512 threads in 64 warps run the same branchy kernel on the same values, first in random order, then sorted.
The counters are a model, not a timing: they are the same on every machine.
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


def utilization(c: Counters) -> float:           # useful lane steps over issued lane steps
    lanes = c.steps * WARP
    return 100.0 * (lanes - c.idle_lane_steps) / lanes


def checksum() -> int:                           # order independent: the sorted run must do the same work
    return sum(y)


def report(name: str, c: Counters) -> None:
    print(f"{name:<8}{c.steps:>8}{c.idle_lane_steps:>18}{utilization(c):>12.1f} percent")


def main() -> int:
    rng = Mt19937(42)                            # fixed seed: two runs and two languages do the same work
    for i in range(N):
        x[i] = rng() % 199 - 99
    below = sum(1 for v in x if v < 0)

    rnd, srt = Counters(), Counters()            # x: 512 values, 254 below 0
    for f in range(0, N, WARP):
        branch_warp(f, N, rnd)
    sum_random = checksum()
    x.sort()                                     # fix one: the warps agree
    for f in range(0, N, WARP):
        branch_warp(f, N, srt)
    sum_sorted = checksum()
    # random: 448 steps, 1540 idle lane steps: 7 steps in every warp
    # sorted: 258 steps,   20 idle lane steps: one warp still disagrees
    # lane utilization: 57 percent against 99 percent, same useful work

    print(f"{N} threads, {N // WARP} warps, {below} values below 0\n")
    print("order      steps   idle_lane_steps   lane utilization")
    report("random", rnd)
    report("sorted", srt)
    useful_rnd = rnd.steps * WARP - rnd.idle_lane_steps       # integer math, as the std::uint64_t of the C++
    useful_srt = srt.steps * WARP - srt.idle_lane_steps
    print(f"\nuseful lane steps: {useful_rnd} against {useful_srt} (the same work)")
    print(f"steps issued: {rnd.steps / srt.steps:.2f} times fewer after sorting; "
          "only the boundary warp still diverges")
    print(f"checksum of y: {sum_random} against {sum_sorted}")

    ok = (below == 254 and rnd.steps == 448 and rnd.idle_lane_steps == 1540 and srt.steps == 258
          and srt.idle_lane_steps == 20 and useful_rnd == useful_srt and sum_random == sum_sorted)
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
