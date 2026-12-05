#!/usr/bin/env python3
"""GPU Cores, SMs and Compute Units in 8 Minutes - slide 6: the compute block as nested structs (Python version of 06_compute_block.cpp)

Run: python3 06_compute_block.py

The generic compute block (streaming multiprocessor on NVIDIA, compute unit on AMD) as a type.
The program builds one block by hand and walks its four parts. Counts are parameters, not vendor facts.
"""
import sys
from dataclasses import dataclass


@dataclass
class ExecutionUnit:                              # slide 5: what a GPU "core" count counts
    alu: bool = True
    registers: int = 16
    fetch_decode: bool = False
    branch_predictor: bool = False


# ---- the slide ----
@dataclass
class Scheduler:                                  # picks a ready warp
    resident_warps: int


@dataclass
class LocalStorage:
    registers_per_thread: int                     # per thread, fastest
    shared_memory_kib: int                        # per block, by hand


@dataclass
class MemoryPath:                                 # the way to VRAM
    l1_kib: int
    l2_kib: int


@dataclass
class ComputeBlock:                               # SM (NVIDIA), CU (AMD)
    scheduler: Scheduler                          # one, not one per unit
    units: list[ExecutionUnit]                    # the "cores"
    local: LocalStorage                           # registers, shared mem
    path: MemoryPath                              # caches, controller
    tensor_units: int                             # matrix units, if any
# ---- end of the slide ----


def main() -> int:
    block = ComputeBlock(Scheduler(4), [ExecutionUnit() for _ in range(64)], LocalStorage(16, 48),
                         MemoryPath(64, 512), 0)

    with_own_control = sum(1 for u in block.units if u.fetch_decode or u.branch_predictor)

    print("compute block (SM on NVIDIA, CU on AMD), counts are model parameters")
    print(f"  scheduler      : 1, holds {block.scheduler.resident_warps} resident warps")
    print(f"  execution units: {len(block.units)}, with their own control logic: {with_own_control}")
    print(f"  local storage  : {block.local.registers_per_thread} registers per thread, "
          f"{block.local.shared_memory_kib} KiB shared memory per block")
    print(f"  memory path    : L1 {block.path.l1_kib} KiB, L2 {block.path.l2_kib} KiB, then VRAM")
    print(f"  tensor units   : {block.tensor_units}")
    print(f"one scheduler in front of {len(block.units)} units: control is paid once per block")
    return 0 if with_own_control == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
