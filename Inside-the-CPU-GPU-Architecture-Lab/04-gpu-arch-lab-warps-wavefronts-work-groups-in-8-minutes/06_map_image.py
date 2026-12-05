#!/usr/bin/env python3
"""Warps, Wavefronts and Work Groups in 8 Minutes - slide 6: map a 1920 by 1080 image (Python version of 06_map_image.cpp)

Run: python3 06_map_image.py

The whole launch of a full HD image as integer arithmetic: blocks, threads, pixels, padded threads, warps.
Change `image` and `block` and read your own numbers. The counts are a model, not a measurement.
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Dim2:
    x: int
    y: int


def blocks_for(image: Dim2, block: Dim2) -> Dim2:            # slide 3
    return Dim2((image.x + block.x - 1) // block.x, (image.y + block.y - 1) // block.y)


def warps_per_block(block: Dim2, lanes: int) -> int:         # slide 4
    threads = block.x * block.y
    return (threads + lanes - 1) // lanes


def main() -> int:
    image, block = Dim2(1920, 1080), Dim2(16, 16)
    grid = blocks_for(image, block)                  # 120 x 68 blocks
    # integer math with //, so every count matches the C++ run exactly
    blocks = grid.x * grid.y                         # 8160
    threads = blocks * block.x * block.y             # 2088960 launched
    pixels = image.x * image.y                       # 2073600 needed
    padded = threads - pixels                        # 15360 do nothing
    # 1080 / 16 = 67.5: the last row of blocks hangs 8 rows below
    warps = blocks * warps_per_block(block, 32)      # 65280

    print(f"image {image.x} x {image.y}, block {block.x} x {block.y}")
    print(f"  grid             {grid.x} x {grid.y} blocks")
    print(f"  blocks           {blocks}")
    print(f"  threads launched {threads}")
    print(f"  pixels needed    {pixels}")
    # :g prints six significant digits, like the default std::cout of a double
    print(f"  padded threads   {padded} ({100.0 * padded / threads:g} percent of the launch)")
    print(f"  warps, 32 lanes  {warps}")
    print(f"  warps, 8 lanes   {blocks * warps_per_block(block, 8)} (the model)")

    covered_rows = grid.y * block.y                  # 68 * 16 = 1088 rows of threads
    covered_cols = grid.x * block.x                  # 120 * 16 = 1920 columns of threads
    print(f"  the grid covers {covered_cols} x {covered_rows} threads: "
          f"{covered_cols - image.x} extra columns, {covered_rows - image.y} extra rows")
    print(f"  check: {covered_rows - image.y} rows x {image.x} columns = "
          f"{(covered_rows - image.y) * image.x} padded threads")
    return 0 if padded == (covered_rows - image.y) * image.x else 1


if __name__ == "__main__":
    sys.exit(main())
