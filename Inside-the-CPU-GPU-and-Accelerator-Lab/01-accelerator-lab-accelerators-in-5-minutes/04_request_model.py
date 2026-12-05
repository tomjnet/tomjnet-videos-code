#!/usr/bin/env python3
"""Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 4: one request as a c++ model (Python version of 04_request_model.cpp)

Run: python3 04_request_model.py

A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
edit them and run again.
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Stage:
    name: str
    cost: str
    us: float


# One offloaded request as data: five stages, three kinds of cost.
REQUEST: list[Stage] = [
    Stage("host prepare", "orchestration", 20.0),  # CPU fills the buffer
    Stage("copy in", "data movement", 400.0),      # PCIe crossing 1
    Stage("launch", "orchestration", 10.0),        # queue the work
    Stage("compute", "compute", 150.0),            # the device works
    Stage("copy out", "data movement", 400.0),     # PCIe crossing 2
]
# typical microseconds for about 8 MB each way: edit and rerun
CPU_ONLY_US = 3000.0                               # same work, no offload


def main() -> int:
    print("one offloaded request (typical values, not measured)\n")
    print(f"  {'stage':<13} {'kind of cost':<14} {'us':>8}")
    for s in REQUEST:
        print(f"  {s.name:<13} {s.cost:<14} {s.us:8.0f}")

    # the three costs of every offload: add the stages of each kind
    kinds = ["compute", "data movement", "orchestration"]
    total = sum(s.us for s in REQUEST)
    print(f"\n  {'kind of cost':<14} {'us':>8} {'share':>7}")
    for kind in kinds:
        kind_sum = sum(s.us for s in REQUEST if s.cost == kind)
        print(f"  {kind:<14} {kind_sum:8.0f} {100.0 * kind_sum / total:6.1f}%")
    print(f"  {'total':<14} {total:8.0f}")
    print(f"\nthe same work on the CPU alone: {CPU_ONLY_US:.0f} us")
    print("the device only speeds up the compute row; the other two rows are the price of asking for help")
    return 0


if __name__ == "__main__":
    sys.exit(main())
