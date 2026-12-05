#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 4: arithmetic intensity and the roofline (Python version of 04_roofline.cpp)

Run: python3 04_roofline.py

The roofline in one function: attainable throughput is the smaller of the peak compute rate and the
memory bandwidth times the arithmetic intensity (operations per byte moved). The GPU below is a model
with typical orders of magnitude, not a measurement: put the numbers of your own device in it.
"""
import sys
from dataclasses import dataclass


# roofline: a kernel is capped by compute or by memory bandwidth
# intensity = arithmetic operations per byte moved from memory
def attainable(peak: float, bandwidth: float, intensity: float) -> float:
    return min(peak, bandwidth * intensity)      # ops per second
# parallel sum: 1 add per 8 bytes loaded = 0.125 ops per byte
# model GPU: 1e13 ops/s, 5e11 bytes/s: the ridge is 20 ops per byte
# 0.125 is far left of the ridge: memory bound, the ALUs mostly wait


@dataclass(frozen=True)
class KernelShape:
    name: str
    ops: float
    bytes: float


def main() -> int:
    peak = 1e13                                  # model: 10 trillion operations per second
    bandwidth = 5e11                             # model: 500 GB per second between the chip and VRAM
    ridge = peak / bandwidth                     # intensity where the two limits meet

    kernels = [
        KernelShape("parallel sum (1 add per 2 floats loaded)", 1.0, 8.0),
        KernelShape("3x3 filter, untiled (17 ops per 9 floats)", 17.0, 36.0),
        KernelShape("3x3 filter, tiled (each float loaded once)", 17.0, 4.0),
        KernelShape("matrix multiply n=1024, full reuse (n/4)", 256.0, 1.0),
    ]

    # :g prints like the default std::cout format (1e+13, 20)
    print(f"model GPU: peak {peak:g} ops/s, bandwidth {bandwidth:g} bytes/s, ridge at {ridge:g} ops per byte\n")
    for k in kernels:
        intensity = k.ops / k.bytes
        ops_per_s = attainable(peak, bandwidth, intensity)
        bound = "memory bound" if intensity < ridge else "compute bound"
        print(f"  {k.name}\n    intensity {intensity:.3f} ops/byte, attainable "
              f"{100.0 * ops_per_s / peak:.3f}% of peak, {bound}")
    print("\nreuse raises intensity: the same bytes feed more arithmetic, so the kernel climbs the roof")

    # the two ends of the list must land on the two sides of the ridge
    ok = attainable(peak, bandwidth, 0.125) < peak and attainable(peak, bandwidth, 256.0) == peak
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
