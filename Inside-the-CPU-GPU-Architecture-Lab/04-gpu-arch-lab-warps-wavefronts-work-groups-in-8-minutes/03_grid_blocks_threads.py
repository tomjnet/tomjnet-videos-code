#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 3: software side: grid, blocks, threads (Python version of 03_grid_blocks_threads.cpp)

Run: python3 03_grid_blocks_threads.py

The software hierarchy as integer arithmetic: how many blocks cover an image, and which pixel a thread owns.
The last part launches a small grid thread by thread and proves that every pixel is covered exactly once.
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Dim2:
    x: int
    y: int


# software hierarchy: a grid of blocks, a block of threads
def blocks_for(image: Dim2, block: Dim2) -> Dim2:
    return Dim2((image.x + block.x - 1) // block.x,   # round up: the
                (image.y + block.y - 1) // block.y)   # grid covers it (integer division, as in C++)


# global id of a thread: block index * block size + local id
def global_id(block_idx: int, block_size: int, local_id: int) -> int:
    return block_idx * block_size + local_id


def show(image: Dim2, block: Dim2) -> None:
    grid = blocks_for(image, block)
    print(f"  image {image.x} x {image.y}, block {block.x} x {block.y}: grid {grid.x} x {grid.y} = "
          f"{grid.x * grid.y} blocks, {block.x * block.y} threads per block")


def main() -> int:
    print("blocks needed (image size over block size, rounded up):")
    show(Dim2(1920, 1080), Dim2(16, 16))
    show(Dim2(1920, 1080), Dim2(32, 32))
    show(Dim2(1000, 1000), Dim2(16, 16))
    show(Dim2(4096, 1), Dim2(256, 1))                # a 1D launch is a block with y = 1

    print("\nglobal id = block index * block size + local id:")
    print(f"  block 0, local 0    -> {global_id(0, 16, 0)}")
    print(f"  block 1, local 0    -> {global_id(1, 16, 0)}")
    print(f"  block 119, local 15 -> {global_id(119, 16, 15)} (last pixel column of 1920)")
    print(f"  block 67, local 8   -> {global_id(67, 16, 8)} (first row below a 1080 row image)")

    # launch a small grid thread by thread: every pixel must be reached exactly once
    image, block = Dim2(50, 30), Dim2(16, 16)
    grid = blocks_for(image, block)
    hits = [0] * (image.x * image.y)
    launched = 0
    outside = 0
    for by in range(grid.y):
        for bx in range(grid.x):                     # blocks are independent: any order works
            for ty in range(block.y):
                for tx in range(block.x):
                    x = global_id(bx, block.x, tx)
                    y = global_id(by, block.y, ty)
                    launched += 1
                    if x >= image.x or y >= image.y:
                        outside += 1
                        continue
                    hits[y * image.x + x] += 1
    wrong = sum(1 for h in hits if h != 1)
    print(f"\nsmall launch, image 50 x 30 with 16 x 16 blocks: grid {grid.x} x {grid.y}")
    print(f"  threads launched: {launched}, pixels: {len(hits)}, threads outside: {outside}")
    print(f"  pixels not covered exactly once: {wrong}")
    return 0 if wrong == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
