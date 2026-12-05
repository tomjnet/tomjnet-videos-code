#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 8: offload time against cpu time (Python version of 08_offload_time.cpp)

Run: python3 08_offload_time.py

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


def transfer_ns(nbytes: float, link: Link, pinned: bool) -> float:
    """Slide 7: one PCIe crossing."""
    wire = nbytes / link.gb_per_s
    staging = 0.0 if pinned else nbytes / HOST_COPY_GBS
    return DMA_SETUP_NS + staging + wire


def offload_ns(w: Work, n: float, link: Link, pinned: bool) -> float:
    """total = pack + transfer in + queue + launch + compute + transfer out"""
    pack = n * w.in_b * PACK_NS_PER_BYTE                 # serialization
    t_in = transfer_ns(n * w.in_b, link, pinned)         # crossing 1
    compute = n * w.dev_ns                               # device cores
    t_out = transfer_ns(n * w.out_b, link, pinned)       # crossing 2
    return pack + t_in + QUEUE_NS + LAUNCH_NS + compute + t_out


def cpu_ns(w: Work, n: float) -> float:
    """The CPU pays none of that: no crossing, no queue, no launch."""
    return n * w.cpu_ns


def breakdown(w: Work, n: float, link: Link, pinned: bool) -> bool:
    """The same six terms, one per line, with the share of each in the total."""
    terms = [("pack", n * w.in_b * PACK_NS_PER_BYTE),
             ("transfer in", transfer_ns(n * w.in_b, link, pinned)),
             ("queue", QUEUE_NS),
             ("launch", LAUNCH_NS),
             ("compute", n * w.dev_ns),
             ("transfer out", transfer_ns(n * w.out_b, link, pinned))]
    total = offload_ns(w, n, link, pinned)
    cpu = cpu_ns(w, n)
    print("%s, n = %.0f, %s, %s buffers" % (w.name, n, link.name, "pinned" if pinned else "pageable"))
    total_sum = 0.0
    for name, ns in terms:
        total_sum += ns
        print("  %-13s %12.2f us  %5.1f %%" % (name, ns / 1e3, 100.0 * ns / total))
    print("  %-13s %12.2f us" % ("offload total", total / 1e3))
    device_wins = total < cpu
    print("  %-13s %12.2f us   -> %s wins, %.1f times faster end to end\n"
          % ("cpu total", cpu / 1e3, "the device" if device_wins else "the CPU",
             cpu / total if device_wins else total / cpu))
    return abs(total_sum - total) <= 1e-6 * total        # the breakdown must add up to offload_ns


def main() -> int:
    light = Work("light work (vector add)", 0.5, 0.05, 8.0, 4.0)
    heavy = Work("heavy work (risk math)", 20.0, 0.5, 8.0, 4.0)
    gen4 = LINKS[1]

    ok = True
    ok = breakdown(light, 256.0, gen4, True) and ok        # fixed costs are almost everything
    ok = breakdown(light, 1048576.0, gen4, True) and ok    # the two transfers are the biggest pieces
    ok = breakdown(light, 1048576.0, gen4, False) and ok   # pageable: the staging copy loses the race
    ok = breakdown(heavy, 1048576.0, gen4, True) and ok    # a lot of work per byte: the device wins clearly

    print("kernel time alone says the device is %.0f times faster on the light work;"
          % (light.cpu_ns / light.dev_ns))
    print("end to end, with both crossings, the lines above tell a different story.")
    print("self check (six terms add up to offload_ns): %s" % ("ok" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
