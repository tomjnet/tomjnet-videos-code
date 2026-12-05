#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 6: from the table to occupancy (Python version of 06_occupancy.cpp)

Run: python3 06_occupancy.py

resident() turns the resource table into a number of resident blocks and the name of the resource
that set it. main() prints every ceiling for one kernel, so the minimum can be read by eye, then
shows how the limit moves when one need changes. Counts are model parameters, not vendor facts.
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


# ---- the slide ----
@dataclass
class Residency:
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
# ---- end of the slide ----


def percent(warps: int, sm: SmLimits) -> int:    # rounded to the nearest percent with integer math, as in C++
    return (100 * warps + sm.max_warps // 2) // sm.max_warps


def show(sm: SmLimits, k: KernelNeeds) -> int:
    per_block = k.block_threads // WARP
    r = resident(sm, k)
    warps = r.blocks * per_block
    print(f"{k.name}: {k.regs_per_thread} registers per thread, {k.shared_kib}"
          f" KiB per block, blocks of {k.block_threads} threads ({per_block} warps)")
    print(f"  ceiling from warp slots    : {sm.max_warps // per_block} blocks")
    print(f"  ceiling from block slots   : {sm.max_blocks} blocks")
    print(f"  ceiling from registers     : {sm.registers // (k.regs_per_thread * k.block_threads)} blocks")
    if k.shared_kib > 0:
        print(f"  ceiling from shared memory : {sm.shared_kib // k.shared_kib} blocks")
    else:
        print("  ceiling from shared memory : none, the kernel uses no shared memory")
    print(f"  resident: {r.blocks} blocks = {warps} of {sm.max_warps} warps, occupancy "
          f"{percent(warps, sm)}%, limit: {r.limit}")
    return percent(warps, sm)


def main() -> int:
    sm = SmLimits()
    base = show(sm, KernelNeeds("particle step", 16, 2, 128))
    print("\nthe same kernel after the compiler keeps fewer values live:")
    fewer = show(sm, KernelNeeds("particle step, 8 registers", 8, 2, 128))
    print("\nthe same kernel with a big tile in shared memory:")
    tiled = show(sm, KernelNeeds("particle step, 16 KiB tile", 8, 16, 128))

    print("\nhalf a block does not fit: every division above is an integer division on purpose")
    ok = base == 50 and fewer == 100 and tiled == 33
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
