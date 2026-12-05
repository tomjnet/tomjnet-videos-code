#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 9: block size against warp size (Python version of 09_block_sizes.cpp)

Run: python3 09_block_sizes.py

The same 1920 x 1080 image with four block shapes. Two kinds of waste are counted: padded threads at the
image edge (the grid is rounded up) and empty lanes in the last warp of every block (the block is not a
multiple of the warp). The simulator then runs one 10 x 10 block to show the empty lanes as a counter.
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


@dataclass(frozen=True)
class Dim2:
    x: int
    y: int


def blocks_for(image: Dim2, block: Dim2) -> Dim2:            # slide 3
    return Dim2((image.x + block.x - 1) // block.x, (image.y + block.y - 1) // block.y)


IMAGE = Dim2(1920, 1080)
LANES = 32


def report(b: Dim2, g: Dim2, warps: int, empty: int) -> None:
    blocks = g.x * g.y
    padded = blocks * b.x * b.y - IMAGE.x * IMAGE.y          # edge threads that fail the bounds test
    empty_total = blocks * empty                              # lanes that never held a thread
    lane_slots = blocks * warps * LANES
    print(f"  {b.x:2} x {b.y:2}  grid {g.x:3} x {g.y:3}  warps per block {warps:2}  empty lanes per block "
          f"{empty:2}  padded threads {padded:6}  lanes without work "
          f"{100.0 * (padded + empty_total) / lane_slots:.1f} percent")


def main() -> int:
    print(f"image {IMAGE.x} x {IMAGE.y}, {LANES} lanes per warp (NVIDIA, for example)")

    # same image, four block shapes, 32 lanes (NVIDIA, for example)
    for b in (Dim2(8, 8), Dim2(10, 10), Dim2(16, 16), Dim2(32, 32)):
        g = blocks_for(IMAGE, b)                 # ceil division
        per_block = b.x * b.y
        warps = (per_block + LANES - 1) // LANES
        empty = warps * LANES - per_block        # lanes with no thread
        report(b, g, warps, empty)
    # 10 x 10: no padded thread, yet 4 warps and 28 empty lanes per block
    # 16 x 16: 8 full warps, threads per block is a multiple of the warp

    print(f"\nthe same effect in the model ({WARP} lanes): one block of 100 threads")
    c = Counters()
    ran = 0

    def count_thread(tid: int, c: Counters) -> None:
        nonlocal ran
        ran += 1

    run_block(count_thread, 100, c)
    print(f"  threads run {ran}, steps (warps) {c.steps}, idle_lane_steps {c.idle_lane_steps}"
          f": the last warp has {c.idle_lane_steps} lanes past n_threads")

    def do_nothing(tid: int, c: Counters) -> None:
        pass

    d = Counters()
    run_block(do_nothing, 256, d)
    print(f"  one block of 256 threads: steps (warps) {d.steps}, idle_lane_steps {d.idle_lane_steps}")
    print("rule: keep the threads per block a multiple of the warp size, and ask the runtime for that size")
    ok = ran == 100 and c.steps == 13 and c.idle_lane_steps == 4 and d.idle_lane_steps == 0
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
