#!/usr/bin/env python3
"""GPU Caches and VRAM in 8 Minutes - slide 7: strided: one line per thread (Python version of 07_strided.cpp)

Run: python3 07_strided.py

The simulator from episode 2, pasted whole, the memory model of slide 5, then the slide.
The table at the end repeats the run for other strides: the transactions follow the stride.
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
    # strided: thread tid reads float tid * 16, one line per thread
    cache = Cache()                          # same cache, 1024 threads
    c = Counters()

    def kernel(tid: int, k: Counters) -> None:
        load(cache, elem(tid * 16), k)       # stride: 16 floats = 64 bytes

    run_mem(kernel, 1024, c)
    # 1024 loads, 1024 transactions: every load is a trip to VRAM
    # 128 warp steps, 128 stalled: no warp ever finds its line
    # 64 KiB moved for 4 KiB used: 16 times the traffic

    report("strided: a[tid * 16]", 1024, c)

    print("\nthe stride sets the traffic (1024 threads each time):")
    for stride in (1, 2, 4, 8, 16, 32):
        cs = Cache()
        k2 = Counters()

        def strided(tid: int, kk: Counters, cs: Cache = cs, stride: int = stride) -> None:
            load(cs, elem(tid * stride), kk)  # default arguments bind this pass's cache and stride

        run_mem(strided, 1024, k2)
        print(f"  stride {stride}\ttransactions {k2.mem_transactions}\tstalled warp steps {k2.stalls}")

    ok = c.mem_transactions == 1024 and c.steps == 128 and c.stalls == 128
    print("counters match the slide" if ok else "MISMATCH with the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
