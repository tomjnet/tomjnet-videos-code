#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 4: hardware side: a block is cut into warps (Python version of 04_block_to_warps.cpp)

Run: python3 04_block_to_warps.py

The hardware view of one block: the 2D block becomes a line of local thread ids, and the line is cut every
`lanes` threads. Prints the warp and the lane of a few threads, and a map of the first rows of the block.
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Dim2:
    x: int
    y: int


# hardware hierarchy: the block is linearized, then cut into warps
def local_tid(tx: int, ty: int, block: Dim2) -> int:
    return ty * block.x + tx


def warps_per_block(block: Dim2, lanes: int) -> int:
    threads = block.x * block.y                      # 16 x 16 = 256
    return (threads + lanes - 1) // lanes            # 32 lanes: 8 warps
# warp of a thread = local_tid // lanes, its lane = local_tid % lanes


def where(tx: int, ty: int, block: Dim2, lanes: int) -> None:
    tid = local_tid(tx, ty, block)
    print(f"  thread (tx {tx:2}, ty {ty:2}): local tid {tid:3} -> warp {tid // lanes:2}, lane {tid % lanes:2}")


def warp_map(block: Dim2, lanes: int, rows: int) -> None:
    print(f"  warp number of every thread, first {rows} rows of the block, {lanes} lanes:")
    for ty in range(rows):
        cells = "".join(f"{local_tid(tx, ty, block) // lanes:3}" for tx in range(block.x))
        print(f"    ty {ty:2}:{cells}")


def main() -> int:
    block = Dim2(16, 16)
    print(f"block 16 x 16 = {block.x * block.y} threads")
    print(f"  model, 8 lanes per warp:              {warps_per_block(block, 8)} warps")
    print(f"  32 lanes per warp (NVIDIA, for example): {warps_per_block(block, 32)} warps")
    print(f"  16 lanes per warp (one subgroup size):  {warps_per_block(block, 16)} warps\n")

    print("model, 8 lanes:")
    where(0, 0, block, 8)
    where(7, 0, block, 8)
    where(8, 0, block, 8)                            # same row, next warp
    where(0, 1, block, 8)
    where(15, 15, block, 8)
    print("32 lanes:")
    where(15, 0, block, 32)
    where(0, 1, block, 32)                           # the next row is still warp 0: a warp is two rows of 16
    where(0, 2, block, 32)
    where(15, 15, block, 32)
    print()

    warp_map(block, 8, 3)
    warp_map(block, 32, 5)
    print("  neighbours in x share a warp; neighbours in y usually do not\n")

    odd = Dim2(10, 10)                               # not a multiple of the warp: the last warp is partly empty
    warps = warps_per_block(odd, 32)
    print(f"block 10 x 10 = 100 threads, 32 lanes: {warps} warps, "
          f"{warps * 32 - odd.x * odd.y} lanes of the last warp hold no thread")
    return 0


if __name__ == "__main__":
    sys.exit(main())
