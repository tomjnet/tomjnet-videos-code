#!/usr/bin/env python3
"""GPU Cores, SMs and Compute Units in 8 Minutes - slide 8: a gpu is the block, copied (Python version of 08_scale_the_block.cpp)

Run: python3 08_scale_the_block.py

A GPU as a list of identical compute blocks. The "core count" is blocks times execution units;
the units per scheduler do not change with the size of the GPU. Counts are model parameters.
"""
import sys
from dataclasses import dataclass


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


@dataclass
class BlockParams:                                # slide 7
    execution_units: int = 64
    registers_per_thread: int = 16
    shared_memory_kib: int = 48
    resident_warps: int = 4
    tensor_units: int = 0


def make_block(p: BlockParams) -> ComputeBlock:
    return ComputeBlock(Scheduler(p.resident_warps),
                        [ExecutionUnit() for _ in range(p.execution_units)],
                        LocalStorage(p.registers_per_thread, p.shared_memory_kib),
                        MemoryPath(64, 512),
                        p.tensor_units)


@dataclass
class Gpu:                                        # the slide's first line
    blocks: list[ComputeBlock]


def make_gpu(n_blocks: int, p: BlockParams) -> Gpu:
    return Gpu([make_block(p) for _ in range(n_blocks)])   # n copies of the same block


def core_count(g: Gpu) -> int:
    return sum(len(b.units) for b in g.blocks)


def units_per_scheduler(g: Gpu) -> int:           # one scheduler per compute block
    return core_count(g) // len(g.blocks)         # integer division, as in the C++


def main() -> int:
    # ---- the slide ----
    # class Gpu: blocks: list[ComputeBlock]   (declared above, the helpers need it)
    small = make_gpu(8, BlockParams())            # 8 blocks x 64 units
    large = make_gpu(64, BlockParams())           # same block, 8x more
    # the marketing "core count" is blocks times execution units
    print(core_count(small))                      # 512
    print(core_count(large))                      # 4096
    # schedulers grow with blocks, not with units: control stays small
    print(units_per_scheduler(large))             # 64
    # ---- end of the slide ----

    print("\n            control paths  execution units  units per control path")
    for name, g in [("small GPU   ", small), ("large GPU   ", large)]:
        print(f"{name}{len(g.blocks):13}{core_count(g):17}{units_per_scheduler(g):24}")
    print(f"8 core CPU  {8:13}{8:17}{1:24}   (every core owns its control)")
    print("a larger GPU runs more warps at once; one thread is not faster, the execution unit is the same")

    ok = (core_count(small) == 512 and core_count(large) == 4096
          and units_per_scheduler(small) == units_per_scheduler(large))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
