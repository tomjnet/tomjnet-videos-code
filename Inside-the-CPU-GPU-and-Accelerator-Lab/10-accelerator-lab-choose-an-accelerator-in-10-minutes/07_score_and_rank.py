#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 7: score, gate and rank (Python version of 07_score_and_rank.cpp)

Run: python3 07_score_and_rank.py
"""
import sys
from dataclasses import dataclass


# The tables of slides 5 and 6.
# Episode 2 traits plus Cost and Risk, 1 (weak) to 5 (strong).
@dataclass(frozen=True)
class Device:
    name: str
    trait: tuple[int, ...]


DEVICES: list[Device] = [
    #                   Prog Determ Thru Prec Power Eco Cost Risk
    Device("CPU",      (5,   3,     2,   5,   2,    5,  5,   5)),
    Device("GPU",      (4,   2,     5,   4,   3,    5,  3,   4)),
    Device("FPGA",     (2,   5,     4,   5,   4,    2,  2,   2)),
    Device("SmartNIC", (3,   4,     4,   2,   4,    3,  3,   3)),
    Device("DPU",      (4,   3,     4,   3,   3,    3,  2,   3)),
    Device("TPU",      (2,   3,     5,   2,   5,    3,  2,   2)),
]


# Market data feed handler: what this workload cares about.
@dataclass(frozen=True)
class Workload:
    name: str
    weight: tuple[int, ...]   # adds up to 100
    fit: tuple[int, ...]      # per device: 0 cannot run it


FEED_HANDLER = Workload(
    "market data feed handler",
    # Prog Determ Thru Prec Power Eco Cost Risk
    (5,    35,    15,  5,   5,    5,  10,  20),
    # CPU GPU FPGA SmartNIC DPU TPU
    (4,   1,  5,   4,       3,  0),
)

Rows = list[tuple[int, str]]


def score(d: Device, w: Workload, device: int) -> int:
    """Score 0 to 100: weighted traits, gated by the fit (episode 2).

    Eight multiplies per device: the cost is thinking, not compute.
    """
    base = sum(wt * tr for wt, tr in zip(w.weight, d.trait))   # at most 100 * 5 = 500
    # Integer division, as in the C++ (base is never negative): the same points on every run.
    return base * w.fit[device] // 25                        # fit 0 erases the device


def rank(w: Workload) -> Rows:
    """Score all six, sort descending (Python's sort is stable), then
    rows[0] is the winner and rows[1] the runner up: keep both."""
    rows: Rows = [(score(d, w, i), d.name) for i, d in enumerate(DEVICES)]
    rows.sort(key=lambda row: row[0], reverse=True)   # stable even reversed: ties keep table order
    print(w.name)
    for points, name in rows:
        print(f"  {name:<9} {points:3d}")
    return rows


def main() -> int:
    rows = rank(FEED_HANDLER)
    print(f"\nwinner    {rows[0][1]:<9} {rows[0][0]:3d}  build it, then measure it end to end")
    print(f"runner up {rows[1][1]:<9} {rows[1][0]:3d}  the baseline of the benchmark and the fallback path")
    print(f"gap       {rows[0][0] - rows[1][0]} points between first and second, "
          f"{rows[1][0] - rows[2][0]} between second and third")
    print("a gap of a few points is a tie: the scorecard narrows the field, a benchmark decides.")

    # The numbers of the slide and of the figure: integer math gives the same table on every toolchain.
    as_slide = rows[:3] == [(72, "FPGA"), (59, "CPU"), (56, "SmartNIC")]
    if not as_slide:
        print("ERROR: the ranking differs from the slide (FPGA 72, CPU 59, SmartNIC 56)")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
