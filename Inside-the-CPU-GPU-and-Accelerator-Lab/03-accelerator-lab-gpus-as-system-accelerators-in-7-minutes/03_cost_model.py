#!/usr/bin/env python3
"""GPUs as System Accelerators in 7 Minutes - slide 3: a model of one offload (Python version of 03_cost_model.cpp)

Run: python3 03_cost_model.py

A model, not a measurement: the parameters are typical orders of magnitude, edit them and
run again. The one measurement at the end times a vector add on one core of this machine.
"""
import statistics
import sys
import time
from array import array
from dataclasses import dataclass


# Typical orders of magnitude, not measurements: edit and rerun.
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


# The harness of the Low Latency C++ Lab: warm up, repeat, keep minimum and median.
_sink = 0


def sink(x: int) -> None:
    """Keeps a result alive, the twin of sink() in the Low Latency C++ Lab harness."""
    global _sink
    _sink = (_sink + x) & 0xFFFFFFFFFFFFFFFF


def bench_ns(f, warmup: int = 3, repeats: int = 21) -> tuple[float, float]:
    """Warm up, repeat, keep the minimum and the median in nanoseconds."""
    for _ in range(warmup):
        f()
    samples = []
    for _ in range(repeats):
        t0 = time.perf_counter_ns()
        f()
        samples.append(time.perf_counter_ns() - t0)
    return float(min(samples)), float(statistics.median_low(samples))


def main() -> int:
    m = Model()
    # :g prints a double the way std::cout does by default (six significant digits)
    print("the model (typical orders of magnitude, not measurements)")
    print(f"  cpu_ns_per_op     {m.cpu_ns_per_op:g} ns")
    print(f"  gpu_ns_per_op     {m.gpu_ns_per_op:g} ns  ("
          f"{m.cpu_ns_per_op / m.gpu_ns_per_op:g}x less per operation)")
    print(f"  launch_ns         {m.launch_ns:g} ns")
    print(f"  copy_setup_ns     {m.copy_setup_ns:g} ns per copy")
    print(f"  link_bytes_per_ns {m.link_bytes_per_ns:g}  (about {m.link_bytes_per_ns:g} GB/s)")
    print(f"  bytes_per_elem    {m.bytes_per_elem:g} bytes, which cost "
          f"{m.bytes_per_elem / m.link_bytes_per_ns:g} ns per element on the link\n")

    print("CPU side of the model, vector add (1 operation per element)")
    for n_model in (1e3, 1e5, 1e7):
        print(f"  n = {n_model:10.0f}  cpu_ns = {cpu_ns(m, n_model, 1):12.0f}")

    # One measurement, so the first parameter can be replaced by your own number.
    # The C++ adds 1'000'000 floats; pure Python is far slower per element, so this
    # twin adds 100'000 to finish in well under a second. array('f') holds 32 bit floats.
    n = 100_000
    a = array("f", [1.5]) * n
    b = array("f", [2.25]) * n
    c = array("f", [0.0]) * n

    def vector_add() -> None:
        for i in range(n):
            c[i] = a[i] + b[i]
        sink(int(c[n // 2]))

    min_ns, median_ns = bench_ns(vector_add)
    # Python pays an interpreter step per element: expect tens of ns, not the ~1 ns of C++.
    print(f"\nthis machine, one core, c[i] = a[i] + b[i] over {n} floats")
    print(f"  min    {min_ns / n:.3f} ns per element")
    print(f"  median {median_ns / n:.3f} ns per element")
    print("  put your number in cpu_ns_per_op and run the next samples again")
    return 0


if __name__ == "__main__":
    sys.exit(main())
