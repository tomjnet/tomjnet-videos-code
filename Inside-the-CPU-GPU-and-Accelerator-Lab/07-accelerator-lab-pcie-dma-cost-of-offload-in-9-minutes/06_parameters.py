#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 6: every parameter on top of the file (Python version of 06_parameters.cpp)

Run: python3 06_parameters.py

A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
edit them and run again.
"""
import sys
from dataclasses import dataclass


# every parameter on top: typical orders of magnitude, edit them
@dataclass(frozen=True)
class Link:
    name: str
    gb_per_s: float                   # x16, one way


LINKS = [Link("PCIe Gen 3 x16", 16.0),
         Link("PCIe Gen 4 x16", 32.0),
         Link("PCIe Gen 5 x16", 64.0)]
DMA_SETUP_NS = 1_000.0                # per transfer: doorbell
QUEUE_NS = 5_000.0                    # wait behind other work
LAUNCH_NS = 10_000.0                  # kernel launch, driver
HOST_COPY_GBS = 10.0                  # pageable to pinned copy
PACK_NS_PER_BYTE = 0.0                # serialization: 0 if flat


# one workload: cost per item on each side, bytes per item each way
@dataclass(frozen=True)
class Work:
    name: str
    cpu_ns: float
    dev_ns: float
    in_b: float
    out_b: float


# the two workloads every sample of this folder uses
WORKS = [Work("heavy work (risk math)", 20.0, 0.5, 8.0, 4.0),
         Work("light work (vector add)", 0.5, 0.05, 8.0, 4.0)]


def main() -> int:
    print("links (x16, one way, typical usable bandwidth)")
    for link in LINKS:
        print("  %-16s %5.1f GB/s  = %4.1f GB/s per lane, %7.4f ns per byte"
              % (link.name, link.gb_per_s, link.gb_per_s / 16.0, 1.0 / link.gb_per_s))

    print("\nfixed costs, paid once per request even for one item")
    print("  DMA setup   %8.0f ns  per transfer, so twice per request" % DMA_SETUP_NS)
    print("  queue wait  %8.0f ns" % QUEUE_NS)
    print("  launch      %8.0f ns" % LAUNCH_NS)
    fixed = 2 * DMA_SETUP_NS + QUEUE_NS + LAUNCH_NS
    print("  total       %8.0f ns  = %.0f us before the first useful byte" % (fixed, fixed / 1000.0))

    print("\ncosts per byte on the host")
    print("  staging copy of pageable memory: %5.1f GB/s = %.3f ns per byte"
          % (HOST_COPY_GBS, 1.0 / HOST_COPY_GBS))
    print("  pack (serialization):            %.3f ns per byte (0: the data is already a flat array)"
          % PACK_NS_PER_BYTE)

    print("\nworkloads: ns per item on each side, bytes per item each way")
    for w in WORKS:
        print("  %-24s cpu %5.2f ns  device %5.2f ns  in %2.0f B  out %2.0f B"
              % (w.name, w.cpu_ns, w.dev_ns, w.in_b, w.out_b))
        for link in LINKS:
            moved = (w.in_b + w.out_b) / link.gb_per_s     # both crossings, per item
            verdict = ("cheaper than the CPU loop, a break even exists" if moved + w.dev_ns < w.cpu_ns
                       else "dearer than computing it on the CPU: never pays")
            print("      %-16s moving one item costs %6.4f ns: %s" % (link.name, moved, verdict))
    print("\nNone of these are measurements. Replace them with the numbers of your own parts.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
