#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 10: overlap and serialization (Python version of 10_overlap.cpp)

Run: python3 10_overlap.py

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
QUEUE_NS = 5_000.0                    # wait behind other work
LAUNCH_NS = 10_000.0                  # kernel launch, driver


@dataclass(frozen=True)
class Work:
    name: str
    cpu_ns: float
    dev_ns: float
    in_b: float
    out_b: float


WORKS = [Work("heavy work (risk math)", 20.0, 0.5, 8.0, 4.0),
         Work("light work (vector add)", 0.5, 0.05, 8.0, 4.0)]


def serial_ns(t_in: float, comp: float, t_out: float, k: int) -> float:
    """k chunks, one stage at a time: every chunk pays all three stages."""
    return k * (t_in + comp + t_out)


def overlapped_ns(t_in: float, comp: float, t_out: float, k: int) -> float:
    """Overlap: PCIe is full duplex and the copy engines run DMA while
    the cores compute, so after chunk 1 the slowest stage sets the pace."""
    slowest = max(t_in, comp, t_out)
    return (t_in + comp + t_out) + (k - 1) * slowest
# best case, three equal stages: close to 3 times faster, never more


def break_even(w: Work, link: Link, pack_ns_per_byte: float) -> float:
    """Break even size with pinned buffers and a pack cost per byte; -1: never."""
    fixed = 2 * DMA_SETUP_NS + QUEUE_NS + LAUNCH_NS
    per_item = w.dev_ns + w.in_b * pack_ns_per_byte + (w.in_b + w.out_b) / link.gb_per_s
    gain = w.cpu_ns - per_item
    return fixed / gain if gain > 0 else -1.0


def format_break_even(n: float) -> str:
    return " %12s" % "never" if n < 0.0 else " %12.0f" % n


def main() -> int:
    # 1. overlap: 16 million items of the heavy work on Gen 4, pinned buffers, in 16 chunks
    w = WORKS[0]
    link = LINKS[1]
    k = 16
    chunk = 16_777_216.0 / k
    t_in = DMA_SETUP_NS + chunk * w.in_b / link.gb_per_s     # DMA in, one chunk
    comp = LAUNCH_NS + chunk * w.dev_ns                      # launch plus compute, one chunk
    t_out = DMA_SETUP_NS + chunk * w.out_b / link.gb_per_s   # DMA out, one chunk
    serial = serial_ns(t_in, comp, t_out, k)
    overlapped = overlapped_ns(t_in, comp, t_out, k)
    print("%s on %s, %d chunks of %.0f items" % (w.name, link.name, k, chunk))
    print("  one chunk: in %.1f us, compute %.1f us, out %.1f us" % (t_in / 1e3, comp / 1e3, t_out / 1e3))
    print("  one stage at a time: %10.2f ms" % (serial / 1e6))
    print("  overlapped:          %10.2f ms   %.2f times faster" % (overlapped / 1e6, serial / overlapped))

    # the bound: three equal stages approach 3 times, a lopsided pipeline gains little
    ok = overlapped <= serial
    print("\nthree equal stages of 100 us, by chunk count")
    for chunks in (1, 2, 4, 16, 256):
        s = serial_ns(100e3, 100e3, 100e3, chunks)
        o = overlapped_ns(100e3, 100e3, 100e3, chunks)
        print("  k = %3d: %.2f times faster" % (chunks, s / o))
        ok = ok and s / o < 3.0 + 1e-9 and o <= s
    lop_s, lop_o = serial_ns(10e3, 500e3, 10e3, 16), overlapped_ns(10e3, 500e3, 10e3, 16)
    print("  lopsided (10, 500, 10 us), k = 16: %.2f times faster: the slowest stage sets the pace"
          % (lop_s / lop_o))

    # 2. serialization: the same break even table with a pack cost per input byte
    print("\nbreak even size in items, by pack cost per byte (0.1 ns per byte is a 10 GB/s pack loop)")
    print("  %-24s %-6s %12s %12s %12s" % ("workload", "pack", "Gen 3", "Gen 4", "Gen 5"))
    for work in WORKS:
        for pack in (0.0, 0.1):
            cells = "".join(format_break_even(break_even(work, lk, pack)) for lk in LINKS)
            print("  %-24s %-6.1f%s" % (work.name, pack, cells))
    # the claim of the slide: with packing, the light work never pays off on any link
    for lk in LINKS:
        ok = ok and break_even(WORKS[1], lk, 0.1) < 0.0

    print("\noverlap needs pinned memory (only DMA runs without the CPU); packing is pure host time")
    print("self check (overlap bounded by 3 times, packed light work never pays): %s"
          % ("ok" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
