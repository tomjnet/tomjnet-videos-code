#!/usr/bin/env python3
"""GPU Caches and VRAM in 8 Minutes - slide 8: reused: free while the working set fits (Python version of 08_reused.cpp)

Run: python3 08_reused.py

The simulator from episode 2, pasted whole, the memory model of slide 5, then the slide.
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


# ---- the memory model of this episode (slide 5), next to the simulator ----
from collections import deque                    # imports of the memory model, kept below the pasted simulator
from dataclasses import field

LINE = 64                                        # one transaction moves a line
FLOAT_SIZE = 4                                   # sizeof(float) in the C++ run


@dataclass
class Cache:
    lines: deque[int] = field(default_factory=deque)     # lines held, oldest first
    capacity: int = 64                                    # 64 lines = 4 KiB of cache


def holds(k: Cache, line: int) -> bool:
    return line in k.lines


def load(k: Cache, addr: int, c: Counters) -> None:
    line = addr // LINE                          # integer division, like the std::uint64_t math of the C++
    if holds(k, line):
        return                                   # hit: no trip to VRAM
    c.mem_transactions += 1                      # miss: one trip, one line
    if len(k.lines) == k.capacity:
        k.lines.popleft()
    k.lines.append(line)                         # FIFO: the oldest line left


def run_mem(kernel: Kernel, n_threads: int, c: Counters) -> None:
    """run_block of episode 2 plus the stall count."""
    for first in range(0, n_threads, WARP):
        before = c.mem_transactions
        run_warp(kernel, first, n_threads, c)
        if c.mem_transactions != before:
            c.stalls += 1                        # a miss on any lane: the whole warp waited


BASE = 0x10000000                                # start of the float array in the modelled VRAM, line aligned


def elem(i: int) -> int:
    """Address of float i."""
    return BASE + i * FLOAT_SIZE


def report(name: str, loads: int, c: Counters) -> None:
    moved = c.mem_transactions * LINE
    used = loads * FLOAT_SIZE
    print(name)
    print(f"  loads              {loads}")
    print(f"  mem_transactions   {c.mem_transactions}")
    print(f"  warp steps         {c.steps}")
    print(f"  stalled warp steps {c.stalls}")
    print(f"  bytes moved        {moved} for {used} bytes used")


def main() -> int:
    cache_a, cache_b = Cache(), Cache()      # two fresh caches of 64 lines
    ca, cb = Counters(), Counters()

    # reused: 16384 threads read one table, again and again
    def small(tid: int, k: Counters) -> None:
        load(cache_a, elem(tid % 256), k)    # 256 floats = 16 lines: fits

    def big(tid: int, k: Counters) -> None:
        load(cache_b, elem(tid % 8192), k)   # 8192 floats = 512 lines

    run_mem(small, 16384, ca)    # 16 transactions: only the first pass
    run_mem(big, 16384, cb)      # 1024: every pass pays again
    # reuse is free only while the working set fits the 64 line cache

    report("small table: 256 floats, 16 lines, 64 passes", 16384, ca)
    report("big table: 8192 floats, 512 lines, 2 passes", 16384, cb)

    print("\nthe same big table with a cache that holds it (512 lines):")
    roomy = Cache(capacity=512)
    cr = Counters()

    def big_roomy(tid: int, k: Counters) -> None:
        load(roomy, elem(tid % 8192), k)

    run_mem(big_roomy, 16384, cr)
    print(f"  mem_transactions   {cr.mem_transactions} (the second pass is free again)")

    ok = ca.mem_transactions == 16 and cb.mem_transactions == 1024 and cr.mem_transactions == 512
    print("counters match the slide" if ok else "MISMATCH with the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
