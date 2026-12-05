#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 7: the padded edge threads (Python version of 07_edge_guard.cpp)

Run: python3 07_edge_guard.py

One kernel with a bounds test, run on two blocks of a 1920 x 1080 image: an interior block where every
thread owns a pixel, and a block of the last row where rows 8 to 15 hang below the image. The counters and
the warp map show which lanes did useful work. A model of the hardware, not a measurement.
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


def warp_map(by: int, height: int) -> None:      # '#' lane owns a pixel, '.' lane is padding
    line = ""
    for warp in range(256 // WARP):
        if warp % 4 == 0:
            line = "   "
        line += " "
        for lane in range(WARP):
            tid = warp * WARP + lane
            line += "#" if by * 16 + tid // 16 < height else "."
        if warp % 4 == 3:
            print(f"{line}   warps {warp - 3} to {warp}")


def run_one_block(inp: list[int], out: list[int], width: int, height: int, bx: int, by: int) -> Counters:
    # one thread of block (bx, by); tid is its local id, 0 to 255
    def kernel(tid: int, c: Counters) -> None:
        x = bx * 16 + tid % 16                   # global pixel column
        y = by * 16 + tid // 16                  # global pixel row
        if x >= width or y >= height:            # padded edge thread
            c.idle_lane_steps += 1               # holds a lane, no work
            return
        out[y * width + x] = 255 - inp[y * width + x]   # invert one pixel

    c = Counters()
    run_block(kernel, 256, c)                    # 256 threads, 32 warps of 8 lanes
    return c


def main() -> int:
    width, height = 1920, 1080
    inp = [i % 256 for i in range(width * height)]
    out = [-1] * len(inp)

    inner = run_one_block(inp, out, width, height, 5, 10)
    print("interior block (5, 10): pixel rows 160 to 175")
    print(f"  steps (warps issued) {inner.steps}, idle_lane_steps {inner.idle_lane_steps}")
    warp_map(10, height)

    edge = run_one_block(inp, out, width, height, 5, 67)
    print("\nedge block (5, 67): pixel rows 1072 to 1087, the image ends at row 1079")
    print(f"  steps (warps issued) {edge.steps}, idle_lane_steps {edge.idle_lane_steps}"
          f" of {edge.steps * WARP} lane steps")
    warp_map(67, height)
    print("  ids run along rows, so the padding fills whole warps here: they fail the test and finish at once")

    written = 0
    wrong = 0
    for i, v in enumerate(out):
        if v == -1:
            continue
        written += 1
        if v != 255 - inp[i]:
            wrong += 1
    print(f"\npixels written by the two blocks: {written} (256 + 128), wrong values: {wrong}")
    ok = wrong == 0 and written == 384 and inner.idle_lane_steps == 0 and edge.idle_lane_steps == 128
    print("check passed" if ok else "check FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
