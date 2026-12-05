#!/usr/bin/env python3
"""GPU Caches and VRAM in 8 Minutes - slide 6: sequential: neighbours share a line (Python version of 06_sequential.cpp)

Run: python3 06_sequential.py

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
    # sequential: thread tid reads float tid, neighbours share a line
    cache = Cache()                          # 64 lines of 64 bytes
    c = Counters()

    def kernel(tid: int, k: Counters) -> None:
        load(cache, elem(tid), k)            # 16 floats fit in one line

    run_mem(kernel, 1024, c)                 # run_block plus stall count
    # 1024 loads, 64 transactions: 16 loads per trip to VRAM
    # 128 warp steps, 64 stalled: every second warp finds its line
    # 4 KiB moved for 4 KiB used

    report("sequential: a[tid]", 1024, c)
    if c.mem_transactions != 0:
        print(f"  loads per trip     {1024 // c.mem_transactions}")    # integer division, as in the C++
    ok = c.mem_transactions == 64 and c.steps == 128 and c.stalls == 64
    print("counters match the slide" if ok else "MISMATCH with the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
