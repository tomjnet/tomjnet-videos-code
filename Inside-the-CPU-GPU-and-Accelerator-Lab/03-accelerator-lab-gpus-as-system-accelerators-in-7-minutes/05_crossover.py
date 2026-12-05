#!/usr/bin/env python3
"""GPUs as System Accelerators in 7 Minutes - slide 5: the crossover and arithmetic intensity (Python version of 05_crossover.cpp)

Run: python3 05_crossover.py

A model, not a measurement. Exits 1 if cpu_ns and gpu_ns differ at the computed crossover.
"""
import sys
from dataclasses import dataclass, replace


# The model of slides 3 and 4: typical orders of magnitude, not measurements.
@dataclass
class Model:
    cpu_ns_per_op: float = 1.0          # one core, data already in RAM
    gpu_ns_per_op: float = 0.02         # thousands of cores, in VRAM
    launch_ns: float = 5_000.0          # kernel launch: a few us
    copy_setup_ns: float = 10_000.0     # fixed cost of each PCIe copy
    link_bytes_per_ns: float = 25.0     # PCIe 4.0 x16: about 25 GB/s
    bytes_per_elem: float = 12.0        # two floats in, one float out


def cpu_ns(m: Model, n: float, ops: float) -> float:
    return n * ops * m.cpu_ns_per_op    # zero PCIe crossings


def gpu_ns(m: Model, n: float, ops: float) -> float:
    copy = (2 * m.copy_setup_ns                     # copy in, copy out
            + n * m.bytes_per_elem / m.link_bytes_per_ns)
    return copy + m.launch_ns + n * ops * m.gpu_ns_per_op


# Break even n: the fixed cost divided by what each element saves.
def crossover(m: Model, ops: float) -> float:
    fixed = 2 * m.copy_setup_ns + m.launch_ns
    saved = (ops * (m.cpu_ns_per_op - m.gpu_ns_per_op)
             - m.bytes_per_elem / m.link_bytes_per_ns)
    return fixed / saved if saved > 0 else -1.0     # -1: the GPU never wins
# ops = 1   (vector add): n about 50'000, speedup tops out near 2x
# ops = 100 (heavy math): n about 256,    speedup close to 40x
# ops = 1 on PCIe 3.0 x4 (4 bytes per ns): -1, transfer bound


def report(link: str, m: Model) -> int:
    bad = 0
    print(link)
    print(f"{'ops':>8}{'ops per byte':>14}{'crossover n':>16}{'max speedup':>16}")
    for ops in (1.0, 2.0, 5.0, 10.0, 100.0):
        n = crossover(m, ops)
        per_elem_gpu = ops * m.gpu_ns_per_op + m.bytes_per_elem / m.link_bytes_per_ns
        head = f"{ops:8.0f}{ops / m.bytes_per_elem:14.2f}"
        if n < 0:
            print(f"{head}{'never':>16}{'below 1x':>16}")
            continue
        print(f"{head}{n:16.0f}{ops * m.cpu_ns_per_op / per_elem_gpu:15.1f}x")
        # Correctness check: at the crossover both sides of the model cost the same.
        if abs(cpu_ns(m, n, ops) - gpu_ns(m, n, ops)) > 1e-6 * cpu_ns(m, n, ops):
            bad += 1
    print()
    return bad


def main() -> int:
    gen4 = Model()                                  # the defaults: PCIe 4.0 x16
    gen3_x4 = replace(gen4, link_bytes_per_ns=4.0)  # PCIe 3.0 x4: about 4 GB/s

    print("arithmetic intensity: operations per byte moved (typical numbers, not measurements)\n")
    bad = report("PCIe 4.0 x16, about 25 bytes per ns", gen4)
    bad += report("PCIe 3.0 x4, about 4 bytes per ns", gen3_x4)
    print("max speedup = the limit for a very large n: the fixed cost is gone, the bytes are not")
    if bad != 0:
        print("FAIL: cpu_ns and gpu_ns differ at the crossover")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
