#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 6: the demo: an untiled matrix multiply (Python version of 06_untiled_kernel.cpp)

Run: python3 06_untiled_kernel.py

C = A x B with N = 8 and one thread per element of C: 64 threads in 4 blocks of 4 x 4 threads.
Every thread loads a whole row of A and a whole column of B from global memory: 16 trips per
thread, 1024 in total. The result is checked against a plain CPU loop.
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


def main() -> int:
    c = Counters()
    for by in range(N // TILE):                  # the grid: 2 x 2 blocks
        for bx in range(N // TILE):
            # ---- the slide ----
            # the simulator from episode 2: run_block, Counters
            def untiled(tid: int, cnt: Counters) -> None:
                row = by * TILE + tid // TILE    # block (by, bx), thread tid
                col = bx * TILE + tid % TILE
                total = 0.0                      # lives in a register
                for k in range(N):               # 2 * N = 16 global loads
                    total += load(A, row * N + k, cnt) * load(B, k * N + col, cnt)
                C[row * N + col] = total         # one global store

            run_block(untiled, TILE * TILE, c)   # 16 threads: 2 warps of 8
            # 4 blocks x 16 threads x 16 loads = 1024 trips to global memory
            # ---- end of the slide ----

    wrong = sum(1 for row in range(N) for col in range(N) if C[row * N + col] != reference(row, col))

    print(f"untiled {N} x {N} multiply: {N * N} threads, blocks of {TILE * TILE}")
    print(f"warps issued        : {c.steps} (2 per block)")
    print(f"idle lane steps     : {c.idle_lane_steps} (16 threads fill 2 warps exactly)")
    print(f"global loads        : {c.mem_transactions}")
    print(f"global loads/thread : {c.mem_transactions // (N * N)}")   # integer division, as in the C++
    print(f"C[0][0] = {C[0]:g}, C[7][7] = {C[N * N - 1]:g}")          # :g prints like std::cout
    print(f"matches the CPU loop: {'yes' if wrong == 0 else 'NO'}")
    return 0 if wrong == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
