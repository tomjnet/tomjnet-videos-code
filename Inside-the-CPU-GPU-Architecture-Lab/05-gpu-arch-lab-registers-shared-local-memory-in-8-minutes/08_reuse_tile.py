#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 8: reuse: many reads, zero trips (Python version of 08_reuse_tile.cpp)

Run: python3 08_reuse_tile.py

The whole tiled multiply: per block, two tile steps of fill (2 global loads per thread) and reuse
(4 products per thread from shared memory, no trip). The end of run_block is the barrier between
the phases. It prints the global loads next to the untiled kernel of slide 6 and checks that both
produce the same matrix.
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
C = [0.0] * (N * N)


def reference(row: int, col: int) -> float:      # plain CPU loop, no counters: the expected value
    total = 0.0
    for k in range(N):
        total += A[row * N + k] * B[k * N + col]
    return total


class Shared:                                    # one per block, on chip: reads and writes count nothing
    def __init__(self) -> None:
        self.a = [[0.0] * TILE for _ in range(TILE)]   # a tile of A: 16 floats
        self.b = [[0.0] * TILE for _ in range(TILE)]   # a tile of B: 16 floats


def untiled_loads(out: list[float]) -> int:      # slide 6 again, for the comparison
    c = Counters()
    for by in range(N // TILE):
        for bx in range(N // TILE):
            def untiled(tid: int, cnt: Counters) -> None:
                row = by * TILE + tid // TILE
                col = bx * TILE + tid % TILE
                total = 0.0
                for k in range(N):
                    total += load(A, row * N + k, cnt) * load(B, k * N + col, cnt)
                out[row * N + col] = total

            run_block(untiled, TILE * TILE, c)
    return c.mem_transactions


def main() -> int:
    c = Counters()
    for by in range(N // TILE):
        for bx in range(N // TILE):
            sh = Shared()                        # every block starts with its own, empty shared memory
            acc = [0.0] * (TILE * TILE)          # on a GPU each running sum is a register of its thread;
            t = 0                                # the model keeps them here because the kernel has two phases

            def fill(tid: int, cnt: Counters) -> None:           # slide 7
                ty, tx = tid // TILE, tid % TILE
                row, col = by * TILE + ty, bx * TILE + tx
                sh.a[ty][tx] = load(A, row * N + (t * TILE + tx), cnt)
                sh.b[ty][tx] = load(B, (t * TILE + ty) * N + col, cnt)

            # ---- the slide ----
            def reuse(tid: int, cnt: Counters) -> None:          # no global trip in here
                ty, tx = tid // TILE, tid % TILE
                for k in range(TILE):            # 4 products from the tile
                    acc[tid] += sh.a[ty][k] * sh.b[k][tx]

            for t in range(N // TILE):           # 2 tile steps per block (fill reads t when it runs)
                run_block(fill, TILE * TILE, c)  # 2 global loads per thread
                run_block(reuse, TILE * TILE, c)   # barrier between the phases
            # per thread: 2 * N / TILE = 4 global loads instead of 16
            # ---- end of the slide ----

            for tid in range(TILE * TILE):       # one global store per thread
                C[(by * TILE + tid // TILE) * N + (bx * TILE + tid % TILE)] = acc[tid]

    untiled_c = [0.0] * (N * N)
    before = untiled_loads(untiled_c)
    wrong = sum(1 for i in range(N * N) if C[i] != untiled_c[i] or C[i] != reference(i // N, i % N))

    # integer division everywhere, as in the C++, so every count matches its run
    print(f"global loads, untiled: {before} ({before // (N * N)} per thread)")
    print(f"global loads, tiled  : {c.mem_transactions} ({c.mem_transactions // (N * N)} per thread)")
    print(f"ratio                : {before // c.mem_transactions} times fewer trips (the tile size)")
    print(f"warps issued, tiled  : {c.steps} (4 blocks x 2 tile steps x 2 phases x 2 warps)")
    print(f"same matrix          : {'yes' if wrong == 0 else 'NO'}")
    return 0 if wrong == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
