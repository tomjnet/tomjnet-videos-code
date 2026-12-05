#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 7: three kernels, three limits (Python version of 07_three_kernels.cpp)

Run: python3 07_three_kernels.py

The practical demo of the episode: occupancy of three kernels on the same SM, with the limiting
resource of each, then the fix that each limit suggests. Counts are model parameters, not vendor
facts: change SmLimits and the needs, rerun, and watch the limit move.
"""
import sys
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


@dataclass
class SmLimits:             # slide 5
    max_warps: int = 96     # warp slots: 768 threads, 8 lanes each
    max_blocks: int = 8     # block slots of the scheduler
    registers: int = 7680   # register file entries of the whole SM
    shared_kib: int = 32    # on chip shared memory, all blocks


@dataclass
class KernelNeeds:          # slide 5
    name: str
    regs_per_thread: int    # live locals of one thread
    shared_kib: int         # shared memory per block, 0 if unused
    block_threads: int      # threads per block, a multiple of WARP


@dataclass
class Residency:            # slide 6
    blocks: int
    limit: str


def resident(sm: SmLimits, k: KernelNeeds) -> Residency:
    per_block = k.block_threads // WARP           # warps per block
    r = Residency(sm.max_warps // per_block, "warp slots")

    def cap(have: int, need: int, why: str) -> None:
        if need > 0 and have // need < r.blocks:  # keep the minimum
            r.blocks, r.limit = have // need, why

    cap(sm.max_blocks, 1, "block size")           # many small blocks
    cap(sm.registers, k.regs_per_thread * k.block_threads, "registers")
    cap(sm.shared_kib, k.shared_kib, "shared memory")
    return r            # occupancy: r.blocks * per_block / max_warps


def occupancy_percent(warps: int, sm: SmLimits) -> int:   # integer rounding, as in C++
    return (100 * warps + sm.max_warps // 2) // sm.max_warps


def print_row(k: KernelNeeds, r: Residency, sm: SmLimits) -> int:
    """Prints one row and returns its percent (the C++ keeps it in g_last_percent)."""
    warps = r.blocks * (k.block_threads // WARP)
    pct = occupancy_percent(warps, sm)
    limit = r.limit
    if warps == sm.max_warps:
        limit = "none, every warp slot is full"
    print(f"  {k.name:<29}{k.regs_per_thread:>3} regs {k.shared_kib:>3} KiB "
          f"{k.block_threads:>4} threads/block  ->  {r.blocks:>2} blocks, "
          f"{warps:>2} of {sm.max_warps} warps, {pct:>3}%   limit: {limit}")
    return pct


def main() -> int:
    print("three kernels on the same SM")
    # ---- the slide ----
    sm = SmLimits()
    kernels = [
        KernelNeeds("saxpy",          4,  0,  64),   # tiny kernel, small blocks
        KernelNeeds("tiled stencil",  8, 12, 128),   # one 12 KiB tile per block
        KernelNeeds("particle step", 16,  2, 128),   # many live locals per thread
    ]
    for k in kernels:
        print_row(k, resident(sm, k), sm)            # warps, occupancy, limit
    # ---- end of the slide ----

    seen = [occupancy_percent(resident(sm, k).blocks * (k.block_threads // WARP), sm)
            for k in kernels]                        # the same numbers again, kept for the check

    print("\nthe fix that each limit suggests")
    fixes = [
        KernelNeeds("saxpy, blocks of 128",          4, 0, 128),   # block size: launch bigger blocks
        KernelNeeds("tiled stencil, 4 KiB tile",     8, 4, 128),   # shared memory: a smaller tile, less reuse
        KernelNeeds("particle step, 10 registers",  10, 2, 128),   # registers: fewer live locals per thread
    ]
    last_percent = 0
    for k in fixes:
        last_percent = print_row(k, resident(sm, k), sm)

    print("\nhigher is not automatically faster: slide 8 computes how much occupancy is enough")
    ok = seen == [67, 33, 50] and last_percent == 100
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
