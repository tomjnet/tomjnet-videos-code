#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 8: run the whole grid in the simulator (Python version of 08_run_grid.cpp)

Run: python3 08_run_grid.py

Every block of the 1920 x 1080 launch goes through the SIMT simulator. The counters must match the
arithmetic of slide 6: 261120 warps issued, 15360 idle lane steps. The same run on a small image shows
how large the padding share can get. A model of the hardware, not a measurement.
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


def run_image(width: int, height: int) -> bool:
    inp = [i % 256 for i in range(width * height)]
    out = [-1] * len(inp)

    def make_kernel(bx: int, by: int) -> Kernel:              # the kernel of slide 7, bound to one block
        def kernel(tid: int, c: Counters) -> None:
            x = bx * 16 + tid % 16
            y = by * 16 + tid // 16
            if x >= width or y >= height:
                c.idle_lane_steps += 1
                return
            i = y * width + x
            out[i] = 255 - inp[i]
        return kernel

    grid = blocks_for(Dim2(width, height), Dim2(16, 16))

    # every block goes through the simulator from episode 2, unchanged
    # (the full 1920 x 1080 grid is about two million kernel calls: a few seconds in Python, same counts as C++)
    c = Counters()
    for by in range(grid.y):
        for bx in range(grid.x):
            run_block(make_kernel(bx, by), 256, c)   # 32 warps of 8
    # steps           = 8160 blocks x 32 warps = 261120
    # idle_lane_steps = 15360: the padded threads below row 1079
    # useful lanes    = 2073600 of 2088960: 99.3 percent

    wrong = sum(1 for i in range(len(inp)) if out[i] != 255 - inp[i])

    blocks = grid.x * grid.y
    lane_steps = c.steps * WARP
    pixels = len(inp)
    print(f"image {width} x {height}, blocks 16 x 16, grid {grid.x} x {grid.y}")
    print(f"  blocks            {blocks}")
    print(f"  steps             {c.steps} (warps issued: blocks x 32)")
    print(f"  lane steps        {lane_steps} (threads launched)")
    print(f"  idle_lane_steps   {c.idle_lane_steps} (predicted: {lane_steps - pixels})")
    # :g prints six significant digits, like the default std::cout of a double
    print(f"  useful lanes      {100.0 * (lane_steps - c.idle_lane_steps) / lane_steps:g} percent")
    print(f"  wrong pixels      {wrong}")
    return wrong == 0 and c.steps == blocks * 32 and c.idle_lane_steps == lane_steps - pixels


def main() -> int:
    ok = run_image(1920, 1080)                   # the launch of the slides: the edge is cheap
    print()
    ok = run_image(100, 40) and ok               # a small image: the same kind of padding is a big share
    print()
    ok = run_image(17, 17) and ok                # one pixel past a block in x and y: three blocks of padding
    print("\n" + ("counters match the arithmetic" if ok else "MISMATCH"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
