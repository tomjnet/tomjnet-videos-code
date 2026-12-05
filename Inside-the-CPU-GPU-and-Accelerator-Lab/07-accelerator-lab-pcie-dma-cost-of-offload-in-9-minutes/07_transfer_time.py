#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 7: transfer time: one crossing (Python version of 07_transfer_time.cpp)

Run: python3 07_transfer_time.py

A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
edit them and run again.
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Link:
    name: str
    gb_per_s: float                   # x16, one way


LINKS = [Link("PCIe Gen 3 x16", 16.0),
         Link("PCIe Gen 4 x16", 32.0),
         Link("PCIe Gen 5 x16", 64.0)]
DMA_SETUP_NS = 1_000.0                # per transfer: doorbell
HOST_COPY_GBS = 10.0                  # pageable to pinned copy


def transfer_ns(nbytes: float, link: Link, pinned: bool) -> float:
    """One PCIe crossing: setup, optional staging copy, bytes on the wire."""
    # bytes divided by GB per second is nanoseconds
    wire = nbytes / link.gb_per_s
    # pageable buffer: the driver copies it into a pinned one first
    staging = 0.0 if pinned else nbytes / HOST_COPY_GBS
    return DMA_SETUP_NS + staging + wire
# 1 GiB pinned: Gen 3 about 67 ms, Gen 4 about 34 ms, Gen 5 17 ms
# 1 GiB pageable: add about 107 ms of host copy on every generation


def format_time(ns: float) -> str:
    if ns < 1e3:
        return "%9.1f ns" % ns
    if ns < 1e6:
        return "%9.2f us" % (ns / 1e3)
    return "%9.2f ms" % (ns / 1e6)


def main() -> int:
    sizes = [("64 B", 64.0), ("4 KiB", 4096.0), ("1 MiB", 1048576.0), ("1 GiB", 1073741824.0)]

    print("%-16s %-8s %12s %12s   %s" % ("link", "size", "pinned", "pageable", "staging / wire"))
    for link in LINKS:
        for name, nbytes in sizes:
            pin = transfer_ns(nbytes, link, True)
            page = transfer_ns(nbytes, link, False)
            print("%-16s %-8s %s %s   %.1fx"
                  % (link.name, name, format_time(pin), format_time(page),
                     (page - pin) / (nbytes / link.gb_per_s)))
    print("\nsmall transfers: the 1 us setup is the whole cost, the link generation does not matter")
    print("large transfers: bandwidth is the whole cost, and a pageable buffer hides a second copy")

    # self check: the two comment lines of the slide
    gib = 1073741824.0
    g3 = transfer_ns(gib, LINKS[0], True) / 1e6
    extra = (transfer_ns(gib, LINKS[2], False) - transfer_ns(gib, LINKS[2], True)) / 1e6
    ok = 66.0 < g3 < 68.0 and 106.0 < extra < 108.0
    print("\nself check (1 GiB: about 67 ms on Gen 3, about 107 ms more when pageable): %s"
          % ("ok" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
