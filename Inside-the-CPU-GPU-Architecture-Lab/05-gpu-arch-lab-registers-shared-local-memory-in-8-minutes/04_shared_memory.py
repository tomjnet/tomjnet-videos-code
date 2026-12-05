#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 4: shared memory: small, on chip, yours (Python version of 04_shared_memory.cpp)

Run: python3 04_shared_memory.py

The memory model of this episode: load() is global memory and counts one transaction per call,
Shared is the on chip memory of one block and counts nothing. Copy 32 values in once, read them
many times, and compare the transactions with reading global memory every time.
"""
import struct                                    # sizeof(float) of the C++ struct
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


# ---- the slide ----
# global memory: every access is a trip off the compute block
def load(mem: list[float], addr: int, c: Counters) -> float:
    c.mem_transactions += 1                      # the counter the demo reads
    return mem[addr]


TILE = 4                                         # blocks of 4 x 4 threads


class Shared:                                    # one per block, on chip
    def __init__(self) -> None:
        self.a = [[0.0] * TILE for _ in range(TILE)]   # a tile of A: 16 floats
        self.b = [[0.0] * TILE for _ in range(TILE)]   # a tile of B: 16 floats
                                                 # 128 bytes, reads count nothing
# ---- end of the slide ----


# sizeof(Shared) in C++: 2 tiles of TILE x TILE floats, 4 bytes each; a Python list has no such size
SHARED_BYTES = struct.calcsize(f"{2 * TILE * TILE}f")


def main() -> int:
    global_a = [float(i + 1) for i in range(TILE * TILE)]
    global_b = [float(2 * i + 1) for i in range(TILE * TILE)]
    reads = 4                                    # every value is needed four times, as in the tiled multiply

    every_time = Counters()                      # no shared memory: go to global memory for every read
    sum_global = 0.0
    for _ in range(reads):
        for i in range(TILE * TILE):
            sum_global += load(global_a, i, every_time) * load(global_b, i, every_time)

    once = Counters()                            # shared memory: one trip per value, then reuse on chip
    sh = Shared()
    for y in range(TILE):
        for x in range(TILE):
            sh.a[y][x] = load(global_a, y * TILE + x, once)
            sh.b[y][x] = load(global_b, y * TILE + x, once)
    sum_shared = 0.0
    for _ in range(reads):
        for y in range(TILE):
            for x in range(TILE):
                sum_shared += sh.a[y][x] * sh.b[y][x]

    same = sum_global == sum_shared              # small integers: exact in a float (and in a Python float)
    print(f"sizeof(Shared) = {SHARED_BYTES} bytes (two tiles of {TILE} x {TILE} floats)")
    print(f"global memory every time: {every_time.mem_transactions} transactions")
    print(f"copy once, then reuse   : {once.mem_transactions} transactions")
    print(f"same result             : {'yes' if same else 'NO'} ({sum_shared:g})")   # :g prints like std::cout
    print(f"each value was used {reads} times, so shared memory made {reads} times fewer trips.")
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
