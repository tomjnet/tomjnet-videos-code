#!/usr/bin/env python3
"""GPUs as System Accelerators in 7 Minutes - slide 4: small n against large n (Python version of 04_small_large.cpp)

Run: python3 04_small_large.py

A model, not a measurement: no device is touched.
"""
import sys
from dataclasses import dataclass


# The model of slide 3: typical orders of magnitude, not measurements.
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


# Two PCIe crossings and one kernel launch around the compute.
def gpu_ns(m: Model, n: float, ops: float) -> float:
    copy = (2 * m.copy_setup_ns                     # copy in, copy out
            + n * m.bytes_per_elem / m.link_bytes_per_ns)
    return copy + m.launch_ns + n * ops * m.gpu_ns_per_op
# n = 1'000:      CPU 1 us,  GPU about 25 us: the CPU wins
# n = 10'000'000: CPU 10 ms, GPU about 5 ms:  the GPU wins, by 2x


def fixed_str(x: float, decimals: int) -> str:
    """Six decimals like std::to_string, then cut (not rounded) to `decimals`, as the C++ does."""
    s = f"{x:f}"
    dot = s.find(".")
    if decimals == 0:
        return s[:dot]
    return s[:dot + 1 + decimals]


def pretty(ns: float) -> str:
    unit = " ns"
    if ns >= 1e6:
        ns /= 1e6
        unit = " ms"
    elif ns >= 1e3:
        ns /= 1e3
        unit = " us"
    return fixed_str(ns, 2) + unit


def main() -> int:
    m = Model()
    print("vector add, 1 operation per element (typical numbers, not measurements)\n")
    print(f"{'n':>12}{'CPU':>14}{'GPU':>14}{'transfer':>12}{'winner':>10}{'ratio':>10}")
    for n in (1e3, 1e4, 1e5, 1e6, 1e7):
        cpu = cpu_ns(m, n, 1)
        gpu = gpu_ns(m, n, 1)
        copy = 2 * m.copy_setup_ns + n * m.bytes_per_elem / m.link_bytes_per_ns
        gpu_wins = gpu < cpu
        ratio = cpu / gpu if gpu_wins else gpu / cpu
        print(f"{fixed_str(n, 0):>12}"
              f"{pretty(cpu):>14}{pretty(gpu):>14}"
              f"{fixed_str(100.0 * copy / gpu, 0) + '%':>12}"
              f"{'GPU' if gpu_wins else 'CPU':>10}"
              f"{fixed_str(ratio, 1) + 'x':>10}")
    print("\ntransfer = share of the GPU time spent on the two PCIe copies")
    # :g prints the double the way std::cout does by default
    print(f"the GPU cores are {m.cpu_ns_per_op / m.gpu_ns_per_op:g}x faster per operation, "
          "yet the task tops out near 2x:")
    print("a transfer bound task, the link sets the speed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
