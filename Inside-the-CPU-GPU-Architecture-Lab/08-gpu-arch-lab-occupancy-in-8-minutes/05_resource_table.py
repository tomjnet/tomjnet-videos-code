#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 5: the resource table in c++ (Python version of 05_resource_table.cpp)

Run: python3 05_resource_table.py

The two structs of the model: what one SM (or CU) has, and what one kernel asks for at launch.
Every count is a parameter chosen so the arithmetic is easy to follow, not a vendor fact:
change the defaults to the table of the part you have.
"""
import sys
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


# ---- the slide ----
@dataclass
class SmLimits:             # one SM or CU: parameters, not facts
    max_warps: int = 96     # warp slots: 768 threads, 8 lanes each
    max_blocks: int = 8     # block slots of the scheduler
    registers: int = 7680   # register file entries of the whole SM
    shared_kib: int = 32    # on chip shared memory, all blocks


@dataclass
class KernelNeeds:          # what one kernel asks for at launch
    name: str
    regs_per_thread: int    # live locals of one thread
    shared_kib: int         # shared memory per block, 0 if unused
    block_threads: int      # threads per block, a multiple of WARP
# ---- end of the slide ----


def main() -> int:
    sm = SmLimits()
    k = KernelNeeds("particle step", 16, 2, 128)

    max_threads = sm.max_warps * WARP
    # integer division (//) everywhere, as in the C++ run
    print("one SM (or CU) of the model")
    print(f"  warp slots              : {sm.max_warps} ({max_threads} threads at {WARP} lanes per warp)")
    print(f"  block slots             : {sm.max_blocks}")
    print(f"  register file entries   : {sm.registers} ({sm.registers // max_threads}"
          " per thread if every warp slot is full)")
    print(f"  shared memory           : {sm.shared_kib} KiB for all resident blocks")

    print(f"one kernel at launch: {k.name}")
    print(f"  registers per thread    : {k.regs_per_thread}")
    print(f"  shared memory per block : {k.shared_kib} KiB")
    print(f"  threads per block       : {k.block_threads} ({k.block_threads // WARP} warps)")

    print("one resident block of this kernel holds")
    print(f"  {k.regs_per_thread * k.block_threads} of {sm.registers} registers, "
          f"{k.shared_kib} of {sm.shared_kib} KiB, "
          f"{k.block_threads // WARP} of {sm.max_warps} warp slots, 1 of {sm.max_blocks} block slots")

    ok = max_threads == 768 and k.block_threads % WARP == 0
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
