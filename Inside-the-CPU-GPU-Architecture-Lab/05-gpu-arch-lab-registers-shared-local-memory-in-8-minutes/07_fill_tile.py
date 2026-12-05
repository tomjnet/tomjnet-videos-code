#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 7: tiling: load a tile once (Python version of 07_fill_tile.cpp)

Run: python3 07_fill_tile.py

The fill phase of one tile step, for one block: the 16 threads work as a team, each one loads one
element of A and one of B into the shared memory of the block. 32 trips, and then both tiles sit
on the chip. The program prints the tiles and checks them against the matrices.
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


# global memory: every access is a trip off the compute block
def load(mem: list[float], addr: int, c: Counters) -> float:
    c.mem_transactions += 1                      # the counter the demo reads
    return mem[addr]


N = 8                                            # C = A x B, N x N, one thread per element of C
TILE = 4                                         # blocks of 4 x 4 threads
# global memory (VRAM in the model); small integers: every product and sum is exact in a float
A = [float(i % 7 + 1) for i in range(N * N)]
B = [float(i % 5 + 1) for i in range(N * N)]


class Shared:                                    # one per block, on chip: reads and writes count nothing
    def __init__(self) -> None:
        self.a = [[0.0] * TILE for _ in range(TILE)]   # a tile of A: 16 floats
        self.b = [[0.0] * TILE for _ in range(TILE)]   # a tile of B: 16 floats


def main() -> int:
    c = Counters()
    sh = Shared()
    by, bx = 0, 1                                # the block in the top right corner of C
    t = 1                                        # second tile step: columns 4 to 7 of A, rows 4 to 7 of B

    # ---- the slide ----
    # tile step t, block (by, bx): each thread fetches two elements
    def fill(tid: int, cnt: Counters) -> None:
        ty, tx = tid // TILE, tid % TILE
        row, col = by * TILE + ty, bx * TILE + tx
        sh.a[ty][tx] = load(A, row * N + (t * TILE + tx), cnt)
        sh.b[ty][tx] = load(B, (t * TILE + ty) * N + col, cnt)

    run_block(fill, TILE * TILE, c)              # 32 global loads, once
    # ---- end of the slide ----

    wrong = 0
    print(f"block ({by}, {bx}), tile step {t}\n\nsh.a        sh.b")
    for y in range(TILE):
        line = ""
        for x in range(TILE):
            line += f"{sh.a[y][x]:g} "           # :g prints like std::cout
            if sh.a[y][x] != A[(by * TILE + y) * N + (t * TILE + x)]:
                wrong += 1
        line += "    "
        for x in range(TILE):
            line += f"{sh.b[y][x]:g} "
            if sh.b[y][x] != B[(t * TILE + y) * N + (bx * TILE + x)]:
                wrong += 1
        print(line)
    print(f"\nglobal loads: {c.mem_transactions} (16 threads x 2), warps issued: {c.steps}")
    print(f"tiles match the matrices: {'yes' if wrong == 0 else 'NO'}")
    return 0 if wrong == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
