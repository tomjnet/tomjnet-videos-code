#!/usr/bin/env python3
"""TPUs and AI Accelerators in 7 Minutes - slide 7: execution shapes: cpu, gpu, tensor accelerator (Python version of 07_execution_shapes.cpp)

Run: python3 07_execution_shapes.py
"""
import sys
from dataclasses import dataclass


# the same n x n matmul on three execution shapes: a model
@dataclass(frozen=True)
class Shape:
    device: str
    unit: str
    lanes: int


SHAPES = [
    Shape("CPU", "fast cores with SIMD, deep caches", 16),
    Shape("GPU", "threads in kernels the host launches", 4096),
    Shape("tensor", "fixed MAC grid, compiler scheduled", 65536),
]


# steps in time = n*n*n / lanes, while memory keeps the lanes fed
def steps(n: int, lanes: int) -> float:
    return n * n * n / lanes


def main() -> int:
    print("execution shapes (round numbers for the model, not a datasheet):")
    for s in SHAPES:
        print(f"  {s.device:<8}{s.lanes:6} lanes  {s.unit}")

    print("\nsteps in time for one n x n product = n*n*n / lanes:")
    header = "       n          MAC steps" + "".join(f"{s.device:>14}" for s in SHAPES)
    print(header)
    for n in (16, 64, 512, 4096):
        # printed with no decimals, as the C++ fixed/setprecision(0): 4096 / 65536 shows as 0
        row = f"{n:8}{n * n * n:19}" + "".join(f"{steps(n, s.lanes):14.0f}" for s in SHAPES)
        print(row)

    print("\nhow to read it:")
    print("  n = 16 has 4096 MAC steps: most lanes of the big devices stay empty,")
    print("  and shipping the data costs more than the math. The CPU wins.")
    print("  n = 4096 keeps every lane busy, if memory can feed them: the division")
    print("  only holds while the data arrives on time, which is the job of the")
    print("  caches (CPU), the tiling library (GPU) or the graph compiler (tensor).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
