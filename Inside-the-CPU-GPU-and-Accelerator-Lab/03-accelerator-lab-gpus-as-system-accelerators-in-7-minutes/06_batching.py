#!/usr/bin/env python3
"""GPUs as System Accelerators in 7 Minutes - slide 6: batching: pay the fixed cost once (Python version of 06_batching.cpp)

Run: python3 06_batching.py

A model, not a measurement: no device is touched.
"""
import sys
from dataclasses import dataclass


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


# 1'000 requests of 1'000 elements each, ops = 1. CPU total: 1 ms.
def one_by_one(m: Model) -> float:
    return 1_000 * gpu_ns(m, 1_000, 1)              # 1'000 launches: 25 ms


def one_batch(m: Model) -> float:
    return gpu_ns(m, 1_000 * 1_000, 1)              # one launch: about 0.5 ms
# Batching amortizes 2'000 copy setups and 1'000 launches into 2
# and 1. The first request now waits for the last: latency goes up.


def main() -> int:
    m = Model()
    cpu = cpu_ns(m, 1_000.0 * 1_000.0, 1)
    print("1000 requests of 1000 elements, vector add (typical numbers, not measurements)\n")
    print(f"  CPU, no offload  {cpu / 1e6:8.3f} ms")
    print(f"  GPU, one by one  {one_by_one(m) / 1e6:8.3f} ms  "
          f"({one_by_one(m) / cpu:.1f}x slower than the CPU)")
    print(f"  GPU, one batch   {one_batch(m) / 1e6:8.3f} ms  "
          f"({cpu / one_batch(m):.1f}x faster than the CPU)\n")

    # Sweep the batch size: the total falls, the time one batch occupies the GPU grows.
    print(f"{'batch size':>12}{'launches':>12}{'total ms':>14}{'one batch us':>16}")
    for batch in (1, 10, 100, 1000):
        launches = 1000 // batch                    # integer division, as in the C++
        per_batch = gpu_ns(m, 1000.0 * batch, 1)
        print(f"{batch:12d}{launches:12d}{launches * per_batch / 1e6:14.3f}{per_batch / 1e3:16.1f}")
    print("\nevery request in a batch gets its answer when the whole batch is done,")
    print("and the first one also waited for the batch to fill: throughput up, latency up")
    return 0


if __name__ == "__main__":
    sys.exit(main())
