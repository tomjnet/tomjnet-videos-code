#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 10: question 5: occupancy (Python version of 10_occupancy.cpp)

Run: python3 10_occupancy.py

Occupancy is resident warps over the most the streaming multiprocessor (SM, a compute unit on AMD
hardware) could hold. The SM below is a model: its counts are parameters, not vendor facts. The table
shows which resource limits four kernels: the sum without a tile, with a small and a large tile, and
a kernel that needs many registers per thread.
"""
import sys
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


# occupancy = resident warps / the most the SM could hold
@dataclass(frozen=True)
class Needs:
    regs_per_thread: int
    shared_bytes_per_block: int


@dataclass(frozen=True)
class Sm:
    max_warps: int
    reg_slots: int
    shared_bytes: int


def resident_warps(n: Needs, sm: Sm, block_threads: int) -> int:
    # integer division everywhere, as in the C++ int math
    by_regs = sm.reg_slots // (n.regs_per_thread * WARP)
    blocks = sm.max_warps if n.shared_bytes_per_block == 0 else sm.shared_bytes // n.shared_bytes_per_block
    by_shared = blocks * (block_threads // WARP)
    return min(sm.max_warps, by_regs, by_shared)
# the sum needs few registers: its shared tile is the limit


@dataclass(frozen=True)
class Row:
    name: str
    needs: Needs


def main() -> int:
    sm = Sm(64, 8192, 16384)                     # model SM: 64 warps, 8192 register slots, 16 KiB shared memory
    block_threads = 64                           # 8 warps per block

    rows = [
        Row("sum, no tile            ", Needs(4, 0)),
        Row("sum, 512 B tile         ", Needs(4, 512)),
        Row("sum, 4 KiB tile         ", Needs(4, 4096)),
        Row("kernel with 40 registers", Needs(40, 0)),
    ]

    print(f"model SM: {sm.max_warps} warps, {sm.reg_slots} register slots, {sm.shared_bytes} bytes of shared memory\n")
    print("kernel                     resident  occupancy  limited by")
    resident: list[int] = []
    for r in rows:
        warps = resident_warps(r.needs, sm, block_threads)
        by_regs = sm.reg_slots // (r.needs.regs_per_thread * WARP)
        if warps == sm.max_warps:
            limit = "the SM itself"
        elif warps == by_regs:
            limit = "registers per thread"
        else:
            limit = "shared memory per block"
        print(f"  {r.name}   {warps}\t      {100 * warps // sm.max_warps}%\t {limit}")
        resident.append(warps)
    print("\nmore occupancy only helps while it hides stalls: after the tile the sum has few stalls left")

    ok = resident == [64, 64, 32, 25]
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
