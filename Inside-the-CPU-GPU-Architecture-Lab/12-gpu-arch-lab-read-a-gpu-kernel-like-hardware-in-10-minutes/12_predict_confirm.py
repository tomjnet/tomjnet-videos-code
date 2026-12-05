#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 12: predict, then let the counters confirm (Python version of 12_predict_confirm.cpp)

Run: python3 12_predict_confirm.py

The three versions of the parallel sum on the same 64 values, run by the simulator from episode 2
(unchanged). The prediction is written first, from reading the code; the counters then confirm it.
The program exits 1 if a sum differs or a counter is not the one the slide shows.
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


# ---- helper of this episode, built on run_warp: the test is the active mask of each warp ----
Test = Callable[[int], bool]                     # test(tid)


def run_block_if(test: Test, body: Kernel, n_threads: int, c: Counters) -> None:
    for first in range(0, n_threads, WARP):
        m: Mask = [first + lane < n_threads and test(first + lane) for lane in range(WARP)]
        if not any(m):
            continue                             # every lane agrees to skip: the warp is not issued

        def masked(tid: int, k: Counters) -> None:
            if m[tid - first]:
                body(tid, k)
            else:
                k.idle_lane_steps += 1           # masked off, but the warp still ran the step

        run_warp(masked, first, n_threads, c)


# ---- global memory model of this episode: counts transactions, not loads ----
NO_STEP = 2**64 - 1                              # std::numeric_limits<std::uint64_t>::max(): no step yet


class Memory:
    def __init__(self, n: int) -> None:
        self.cell: list[int] = [(i * 7) % 10 + 1 for i in range(n)]
        self.last_step: list[int] = [NO_STEP] * 3    # per site: 0 and 1 are the two loads, 2 is the store
        self.last_addr: list[int] = [-2] * 3

    def load(self, c: Counters, site: int, addr: int) -> int:
        joins = (c.steps == self.last_step[site]         # same warp step
                 and addr == self.last_addr[site] + 1)   # the next address
        if not joins:
            c.mem_transactions += 1                      # a new trip to VRAM
        self.last_step[site] = c.steps
        self.last_addr[site] = addr
        return self.cell[addr]

    def store(self, c: Counters, addr: int, v: int) -> None:   # same rule, site 2
        joins = c.steps == self.last_step[2] and addr == self.last_addr[2] + 1
        if not joins:
            c.mem_transactions += 1
        self.last_step[2] = c.steps
        self.last_addr[2] = addr
        self.cell[addr] = v


N = 64                                           # one block of 64 threads, 8 warps of 8 lanes


def reduce_interleaved(x: Memory) -> Counters:
    c = Counters()
    s = 1

    def add(tid: int, k: Counters) -> None:
        x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s))

    def test(tid: int) -> bool:
        return tid % (2 * s) == 0

    while s < N:
        run_block_if(test, add, N, c)
        s *= 2
    return c


def reduce_sequential(x: Memory) -> Counters:
    c = Counters()
    s = N // 2

    def add(tid: int, k: Counters) -> None:
        x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s))

    def test(tid: int) -> bool:
        return tid < s

    while s > 0:
        run_block_if(test, add, N, c)
        s //= 2
    return c


def reduce_shared(x: Memory) -> Counters:
    c = Counters()
    tile = [0] * N                               # shared memory of the block

    def fill(tid: int, k: Counters) -> None:
        tile[tid] = x.load(k, 0, tid)

    run_block(fill, N, c)
    s = N // 2

    def add(tid: int, k: Counters) -> None:
        tile[tid] += tile[tid + s]

    def test(tid: int) -> bool:
        return tid < s

    while s > 0:
        run_block_if(test, add, N, c)
        s //= 2
    x.store(c, 0, tile[0])
    return c


def report(name: str, c: Counters) -> None:
    print(f"  {name}: steps {c.steps}, idle lane steps {c.idle_lane_steps}, memory transactions {c.mem_transactions}")


def main() -> int:
    x1, x2, x3 = Memory(N), Memory(N), Memory(N)
    expected = sum(x1.cell)

    print("prediction: memory bound (0.125 ops per byte), divergent test, strided loads, then PCIe\n")

    # prediction from the checklist, before any counter is read:
    #   divergence and strided loads hurt first, then the PCIe upload
    a = reduce_interleaved(x1)                   # first try
    b = reduce_sequential(x2)                    # shape fixed
    d = reduce_shared(x3)                        # plus reuse
    report("interleaved", a)       # steps 31  idle 185  transactions 189
    report("sequential", b)        # steps 10  idle  17  transactions  30
    report("shared tile", d)       # steps 18  idle  17  transactions   9
    # same sum, 63 adds each time: only the hardware journey changed

    print(f"\nsums: {x1.cell[0]}, {x2.cell[0]}, {x3.cell[0]} (expected {expected})")
    # integer division, like the std::uint64_t math of the C++: same whole percentages
    print(f"lane utilization: {100 * 63 // (a.steps * WARP)}% interleaved, "
          f"{100 * 63 // (b.steps * WARP)}% sequential")

    sums = x1.cell[0] == expected and x2.cell[0] == expected and x3.cell[0] == expected
    counters = (a.steps == 31 and a.idle_lane_steps == 185 and a.mem_transactions == 189
                and b.steps == 10 and b.idle_lane_steps == 17 and b.mem_transactions == 30
                and d.steps == 18 and d.idle_lane_steps == 17 and d.mem_transactions == 9)
    print("confirmed: the counters match the prediction" if sums and counters else "error: a counter or a sum is off")
    return 0 if sums and counters else 1


if __name__ == "__main__":
    sys.exit(main())
