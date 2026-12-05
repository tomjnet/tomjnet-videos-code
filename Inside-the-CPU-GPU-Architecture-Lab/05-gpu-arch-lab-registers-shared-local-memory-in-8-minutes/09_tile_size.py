#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 9: tile size: trips against bytes (Python version of 09_tile_size.cpp)

Run: python3 09_tile_size.py

The tiled multiply of slide 8 with the tile size as a run time parameter (a block is tile x tile
threads). report() runs it in the simulator, compares the measured global loads with the formula
on the slide, and checks the matrix. Trips fall with the tile, shared memory grows with its square.
"""
import struct                                    # sizeof(float) of the C++ check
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
# global memory (VRAM in the model); small integers: every product and sum is exact in a float
A = [float(i % 7 + 1) for i in range(N * N)]
B = [float(i % 5 + 1) for i in range(N * N)]
C = [0.0] * (N * N)
SIZEOF_FLOAT = struct.calcsize("f")              # 4, as sizeof(float) in the C++


def reference(row: int, col: int) -> float:      # plain CPU loop, no counters: the expected value
    total = 0.0
    for k in range(N):
        total += A[row * N + k] * B[k * N + col]
    return total


failures = 0


def report(tile: int, loads: int, nbytes: int) -> None:   # runs the simulator, compares
    global failures
    c = Counters()
    for by in range(N // tile):
        for bx in range(N // tile):
            sha = [0.0] * (tile * tile)          # shared memory of the block
            shb = [0.0] * (tile * tile)
            acc = [0.0] * (tile * tile)          # one register per thread
            t = 0

            def fill(tid: int, cnt: Counters) -> None:
                ty, tx = tid // tile, tid % tile
                row, col = by * tile + ty, bx * tile + tx
                sha[tid] = load(A, row * N + (t * tile + tx), cnt)
                shb[tid] = load(B, (t * tile + ty) * N + col, cnt)

            def reuse(tid: int, cnt: Counters) -> None:
                ty, tx = tid // tile, tid % tile
                for k in range(tile):
                    acc[tid] += sha[ty * tile + k] * shb[k * tile + tx]

            for t in range(N // tile):           # fill reads t when it runs
                run_block(fill, tile * tile, c)
                run_block(reuse, tile * tile, c)
            for tid in range(tile * tile):
                C[(by * tile + tid // tile) * N + (bx * tile + tid % tile)] = acc[tid]
    wrong = sum(1 for i in range(N * N) if C[i] != reference(i // N, i % N))
    ok = wrong == 0 and c.mem_transactions == loads and 2 * tile * tile * SIZEOF_FLOAT == nbytes
    if not ok:
        failures += 1
    print(f"  {tile}\t{loads}\t\t{c.mem_transactions}\t\t{nbytes}\t\t"
          f"{c.idle_lane_steps}\t\t{'ok' if ok else 'MISMATCH'}")


def main() -> int:
    print("tile\tformula loads\tmeasured loads\tshared bytes\tidle lane steps\tcheck")
    # ---- the slide ----
    for tile in (1, 2, 4, 8):                    # N = 8, 64 threads
        loads = 2 * N * N * N // tile            # 1024, 512, 256, 128 (integer math, as in the C++)
        nbytes = 2 * tile * tile * 4             # 8, 32, 128, 512 per block
        report(tile, loads, nbytes)              # runs the simulator, compares
    # trips fall with the tile, shared memory grows with its square
    # ---- end of the slide ----

    print("\ntile 1 is the untiled kernel; tile 8 loads every element exactly once.")
    print("blocks smaller than a warp (tile 1 and 2) leave padded lanes idle: see the counter.")
    print("the price is shared memory per block, which limits how many blocks are resident (episode 8).")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
