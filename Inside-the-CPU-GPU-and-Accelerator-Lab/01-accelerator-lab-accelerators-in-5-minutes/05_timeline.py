#!/usr/bin/env python3
"""Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 5: the timeline and the shares (Python version of 05_timeline.cpp)

Run: python3 05_timeline.py

A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
edit them and run again.
"""
import sys
from dataclasses import dataclass


# the model of slide 4
@dataclass(frozen=True)
class Stage:
    name: str
    cost: str
    us: float


REQUEST: list[Stage] = [
    Stage("host prepare", "orchestration", 20.0),  # CPU fills the buffer
    Stage("copy in", "data movement", 400.0),      # PCIe crossing 1
    Stage("launch", "orchestration", 10.0),        # queue the work
    Stage("compute", "compute", 150.0),            # the device works
    Stage("copy out", "data movement", 400.0),     # PCIe crossing 2
]
CPU_ONLY_US = 3000.0                               # same work, no offload


def offload_us(mb: float) -> float:
    """The same request for another input size. Fixed costs stay (prepare, launch, 10 us to set up
    each copy), the rest scales with the megabytes. At 8 MB it gives the numbers of the slide."""
    return 20.0 + 10.0 + 2.0 * (10.0 + 48.75 * mb) + 18.75 * mb


def cpu_us(mb: float) -> float:
    return 375.0 * mb


def main() -> int:
    print("timeline of one offloaded request (typical values, not measured)\n")
    print("   start      stage         share  kind of cost")

    total = sum(s.us for s in REQUEST)                   # 980 us
    at = 0.0
    for s in REQUEST:                                    # the timeline
        print(f"{at:6.0f} us  {s.name:<13} {100.0 * s.us / total:5.1f}%  {s.cost}")
        at += s.us                                       # next start
    print(f"device compute: {CPU_ONLY_US / 150.0:.0f}x")   # 20x
    print(f"whole request:  {CPU_ONLY_US / total:.1f}x")   # 3.1x

    print("\nshrink the job: the fixed costs stay, the compute saving shrinks\n")
    print(f"  {'input MB':>10} {'offload us':>12} {'CPU only us':>12}  winner")
    sizes_mb = [0.01, 0.05, 0.25, 1.0, 8.0, 64.0]
    for mb in sizes_mb:
        off = offload_us(mb)
        cpu = cpu_us(mb)
        winner = "offload" if off < cpu else "CPU alone"
        print(f"  {mb:10.2f} {off:12.1f} {cpu:12.1f}  {winner}")
    print("\nthe question is never how fast the device is, but how fast the request is, end to end")
    return 0


if __name__ == "__main__":
    sys.exit(main())
