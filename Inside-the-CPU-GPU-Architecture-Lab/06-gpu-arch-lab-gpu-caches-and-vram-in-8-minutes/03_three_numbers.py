#!/usr/bin/env python3
"""GPU Caches and VRAM in 8 Minutes - slide 3: capacity, bandwidth and latency (Python version of 03_three_numbers.cpp)

Run: python3 03_three_numbers.py

A model, not a measurement: typical orders of magnitude, so the three numbers can be told apart.
"""
import sys

LATENCY_NS = 100.0                       # paid once per transaction
BYTES_PER_NS = 500.0                     # 500 GB per second


def transfer_ns(num_bytes: float) -> float:
    """One trip to VRAM = latency + bytes / bandwidth (typical values)."""
    return LATENCY_NS + num_bytes / BYTES_PER_NS
# one 64 B line:   100.1 ns, almost all of it latency
# 1 MiB at once:   about 2.2 microseconds, almost all bandwidth
# 1 MiB as 16384 separate lines: about 1.6 ms, 750 times slower


def row(what: str, trips: float, bytes_per_trip: float) -> None:
    total = trips * transfer_ns(bytes_per_trip)
    latency_share = 100.0 * (trips * LATENCY_NS) / total
    print(f"{what:<34}{total:14.1f} ns{latency_share:9.1f} % latency")


def main() -> int:
    mib = 1024.0 * 1024.0
    print("model: 100 ns per trip, 500 GB per second (typical orders of magnitude, not a measurement)\n")
    row("one 64 B line", 1.0, 64.0)
    row("1 MiB in one transaction", 1.0, mib)
    row("1 MiB as 16384 separate lines", mib / 64.0, 64.0)
    row("1 GiB in one transaction", 1.0, 1024.0 * mib)

    ratio = (mib / 64.0) * transfer_ns(64.0) / transfer_ns(mib)
    print(f"\nsame bytes, many small trips against one big trip: {ratio:.0f} times slower in the model")
    print("real hardware overlaps trips, so the gap is smaller; the direction holds")
    print("capacity does not appear in the formula at all: it only says whether the data fits")
    return 0


if __name__ == "__main__":
    sys.exit(main())
