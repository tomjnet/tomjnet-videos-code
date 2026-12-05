#!/usr/bin/env python3
"""GPU Cores, SMs and Compute Units in 8 Minutes - slide 5: an execution unit in c++ (Python version of 05_execution_unit.cpp)

Run: python3 05_execution_unit.py

A model, not a driver: a program cannot list the parts inside a GPU, so the two dataclasses describe
them and the program prints the difference. Every number is a parameter of the model, not a vendor fact.
"""
import sys
from dataclasses import dataclass


# ---- the slide ----
@dataclass
class CpuCore:                     # built to finish ONE thread soon
    fetch_decode: bool = True      # its own instruction stream
    branch_predictor: bool = True  # guesses, repairs wrong guesses
    out_of_order: bool = True      # reorders hundreds of instructions
    private_cache_kib: int = 1024  # L1 plus L2, per core


@dataclass
class ExecutionUnit:               # what a GPU "core" count counts
    alu: bool = True               # integer and floating point math
    registers: int = 16            # the locals of one thread
    fetch_decode: bool = False     # the instruction is issued to it
    branch_predictor: bool = False  # no guess: a mask idles the lane
# ---- end of the slide ----


def yes_no(b: bool) -> str:
    return "yes" if b else "no"


def main() -> int:
    core = CpuCore()
    unit = ExecutionUnit()

    print("feature             CPU core   GPU execution unit")
    print(f"fetch and decode    {yes_no(core.fetch_decode)}        {yes_no(unit.fetch_decode)}"
          "  (the instruction is issued to the group)")
    print(f"branch predictor    {yes_no(core.branch_predictor)}        {yes_no(unit.branch_predictor)}"
          "  (the active mask idles the lane instead)")
    print(f"out of order        {yes_no(core.out_of_order)}        no"
          "  (the model has no such field at all)")
    print(f"ALU                 yes        {yes_no(unit.alu)}")
    print(f"private cache KiB   {core.private_cache_kib}       0   (caches belong to the compute block)")
    print(f"registers           (many)     {unit.registers}  (a parameter of the model)")

    cpu_control = int(core.fetch_decode) + int(core.branch_predictor) + int(core.out_of_order)
    gpu_control = int(unit.fetch_decode) + int(unit.branch_predictor)
    print(f"\ncontrol features: CPU core {cpu_control}, GPU execution unit {gpu_control}")
    print("a GPU core count counts execution units, so it cannot be compared with a CPU core count")
    return 0 if (cpu_control == 3 and gpu_control == 0) else 1


if __name__ == "__main__":
    sys.exit(main())
