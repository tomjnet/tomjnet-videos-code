#!/usr/bin/env python3
"""GPU Cores, SMs and Compute Units in 8 Minutes - slide 7: print the inventory (Python version of 07_inventory.cpp)

Run: python3 07_inventory.py

The demo of the episode: a generic compute block built from parameters, printed as an inventory.
Change a default in BlockParams, run again, and read the new inventory.
"""
import sys
from dataclasses import dataclass, replace

WARP = 8                                          # lanes per warp in the model (32 on NVIDIA, for example)


@dataclass
class ExecutionUnit:
    alu: bool = True
    registers: int = 16
    fetch_decode: bool = False
    branch_predictor: bool = False


@dataclass
class Scheduler:
    resident_warps: int


@dataclass
class LocalStorage:
    registers_per_thread: int
    shared_memory_kib: int


@dataclass
class MemoryPath:
    l1_kib: int
    l2_kib: int


@dataclass
class ComputeBlock:                               # slide 6
    scheduler: Scheduler
    units: list[ExecutionUnit]
    local: LocalStorage
    path: MemoryPath
    tensor_units: int


# ---- the slide, part 1 ----
@dataclass
class BlockParams:            # counts are parameters, not vendor facts
    execution_units: int = 64
    registers_per_thread: int = 16
    shared_memory_kib: int = 48
    resident_warps: int = 4
    tensor_units: int = 0
# ---- end of part 1 ----


def make_block(p: BlockParams) -> ComputeBlock:
    return ComputeBlock(Scheduler(p.resident_warps),
                        [ExecutionUnit(registers=p.registers_per_thread) for _ in range(p.execution_units)],
                        LocalStorage(p.registers_per_thread, p.shared_memory_kib),
                        MemoryPath(64, 512),      # cache sizes of the model, in KiB
                        p.tensor_units)


def row(part: str, count: int, job: str) -> None:
    print(f"{part:<16}{count:>3}  {job}")


def print_inventory(b: ComputeBlock) -> None:
    row("scheduler", 1, "picks which warp runs next")
    row("resident warps", b.scheduler.resident_warps, "loaded and ready, the scheduler picks among them")
    row("execution units", len(b.units), "ALU plus registers, no fetch, no predictor")
    row("registers", b.local.registers_per_thread, "per thread: the locals of a kernel, fastest storage")
    row("shared mem KiB", b.local.shared_memory_kib, "per block, on chip, managed by the programmer")
    row("L1 cache KiB", b.path.l1_kib, "memory path, shared by every thread of the block")
    row("L2 cache KiB", b.path.l2_kib, "memory path, then the controller and VRAM")
    row("tensor units", b.tensor_units, "fixed function matrix multiply, optional")


def register_storage(b: ComputeBlock) -> int:    # every resident thread needs its own set
    return b.scheduler.resident_warps * WARP * b.local.registers_per_thread


def main() -> int:
    # ---- the slide, part 2 ----
    block = make_block(BlockParams())
    print_inventory(block)        # one line per part, with its job
    # scheduler         1  picks which warp runs next
    # execution units  64  ALU plus registers, no fetch, no predictor
    # ---- end of part 2 ----

    wide = replace(BlockParams(), registers_per_thread=32)   # change one parameter
    block2 = make_block(wide)
    print("\nwith 32 registers per thread:")
    print_inventory(block2)

    before = register_storage(block)
    after = register_storage(block2)
    print(f"\nregister storage = resident warps x {WARP} lanes x registers per thread")
    print(f"  16 registers per thread: {before} registers in the block")
    print(f"  32 registers per thread: {after} registers in the block")
    print("registers decide how many warps fit: the occupancy episode comes back to this")
    return 0 if after == 2 * before else 1


if __name__ == "__main__":
    sys.exit(main())
