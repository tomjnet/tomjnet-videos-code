#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 9: sweep the size, find the break even (Python version of 09_break_even.cpp)

Run: python3 09_break_even.py

A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
edit them and run again. This is the calculator of the episode: every parameter is on top.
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


WORKS = [Work("heavy work (risk math)", 20.0, 0.5, 8.0, 4.0),
         Work("light work (vector add)", 0.5, 0.05, 8.0, 4.0)]
SWEEP_MAX = 16_777_216.0


def transfer_ns(nbytes: float, link: Link, pinned: bool) -> float:
    """Slide 7: one PCIe crossing."""
    wire = nbytes / link.gb_per_s
    staging = 0.0 if pinned else nbytes / HOST_COPY_GBS
    return DMA_SETUP_NS + staging + wire


def offload_ns(w: Work, n: float, link: Link, pinned: bool) -> float:
    """Slide 8: the offload end to end."""
    pack = n * w.in_b * PACK_NS_PER_BYTE
    t_in = transfer_ns(n * w.in_b, link, pinned)
    compute = n * w.dev_ns
    t_out = transfer_ns(n * w.out_b, link, pinned)
    return pack + t_in + QUEUE_NS + LAUNCH_NS + compute + t_out


def cpu_ns(w: Work, n: float) -> float:
    return n * w.cpu_ns


def per_item_ns(w: Work, link: Link) -> float:
    """What one more item costs on the device side with pinned buffers: compute, pack and both crossings."""
    return w.dev_ns + w.in_b * PACK_NS_PER_BYTE + (w.in_b + w.out_b) / link.gb_per_s


def print_row(n: float, cpu: float, dev: float, winner: str) -> None:
    print("  n = %10.0f   cpu %12.2f us   device %12.2f us   %s" % (n, cpu / 1e3, dev / 1e3, winner))


def sweep(w: Work, link: Link) -> bool:
    """Returns False when the sweep and the closed form disagree."""
    print("%s on %s" % (w.name, link.name))
    first_win = -1.0                  # first row the device wins, for the self check
    last_loss = 0.0                   # last row the CPU wins before that

    # sweep the size: print both times, mark who wins the row
    n = 64.0
    while n <= SWEEP_MAX:
        cpu, dev = cpu_ns(w, n), offload_ns(w, n, link, True)
        print_row(n, cpu, dev, "device" if dev < cpu else "cpu")
        if dev < cpu and first_win < 0.0:
            first_win = n
        if dev >= cpu:
            last_loss = n
        n *= 4
    # closed form: fixed costs over the gain per item, 2 PCIe crossings
    fixed = 2 * DMA_SETUP_NS + QUEUE_NS + LAUNCH_NS
    gain = w.cpu_ns - per_item_ns(w, link)       # <= 0: never
    break_even = fixed / gain if gain > 0 else -1.0

    if break_even < 0.0:
        print("  break even: never. One more item costs %.4f ns on the device side and %.4f ns on the CPU.\n"
              % (per_item_ns(w, link), w.cpu_ns))
        return first_win < 0.0        # the sweep must not have found a win either
    print("  break even: %.0f items (%.0f ns fixed / %.4f ns gained per item); speedup limit %.1fx\n"
          % (break_even, fixed, gain, w.cpu_ns / per_item_ns(w, link)))
    if first_win < 0.0:
        return break_even > SWEEP_MAX  # beyond the sweep
    return last_loss <= break_even <= first_win


def main() -> int:
    ok = True
    for w in WORKS:
        for link in LINKS:
            ok = sweep(w, link) and ok

    print("heavy work: the fixed 17 us decide, every generation breaks even near 900 items")
    print("light work: the link decides, and on Gen 3 moving an item costs more than computing it")
    print("self check (sweep and closed form agree): %s" % ("ok" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
