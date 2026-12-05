#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 9: sensitivity: the weights are yours (Python version of 09_sensitivity.cpp)

Run: python3 09_sensitivity.py
"""
import sys
from dataclasses import dataclass, replace
from enum import IntEnum


# The tables, the score and the rank of slides 5 to 7.
class Trait(IntEnum):
    PROG = 0
    DETERM = 1
    THRU = 2
    PREC = 3
    POWER = 4
    ECO = 5
    COST = 6
    RISK = 7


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
    base = sum(wt * tr for wt, tr in zip(w.weight, d.trait))   # at most 100 * 5 = 500
    # Integer division, as in the C++ (base is never negative): the same points on every run.
    return base * w.fit[device] // 25                        # fit 0 erases the device


def rank(w: Workload) -> Rows:
    rows: Rows = [(score(d, w, i), d.name) for i, d in enumerate(DEVICES)]
    rows.sort(key=lambda row: row[0], reverse=True)   # stable even reversed: ties keep table order
    if w.name:
        print(w.name)
        for points, name in rows:
            print(f"  {name:<9} {points:3d}")
    return rows


def main() -> int:
    rank(FEED_HANDLER)
    print()

    # The weights are yours. Same workload, a different company:
    # four engineers, no FPGA experience, three months to ship.
    small_team = replace(
        FEED_HANDLER,
        name="feed handler, small team",
        #       Prog Determ Thru Prec Power Eco Cost Risk
        weight=(10,  20,    10,  0,   5,    5,  15,  35),
    )
    flipped = rank(small_team)   # CPU 66, FPGA 58, SmartNIC 53

    # Determinism led before: FPGA 72, CPU 59. The winner flipped.
    # A gap of a few points is a tie: prototype both, then decide.

    # Where does it flip? Move weight from determinism to delivery risk, five points at a time.
    print("\nmoving weight from determinism to risk, 5 points per step")
    print(f"  {'determ':>7} {'risk':>5}   {'winner':<9} {'score':>6}   {'second':<9} {'score':>6}")
    weight = list(FEED_HANDLER.weight)
    while weight[Trait.DETERM] >= 5:
        sweep = replace(FEED_HANDLER, name="", weight=tuple(weight))   # an empty name keeps rank() quiet
        rows = rank(sweep)
        gap = rows[0][0] - rows[1][0]
        tie = "   a tie: prototype both" if gap <= 3 else ""
        print(f"  {weight[Trait.DETERM]:7d} {weight[Trait.RISK]:5d}   {rows[0][1]:<9} {rows[0][0]:6d}   "
              f"{rows[1][1]:<9} {rows[1][0]:6d}{tie}")
        weight[Trait.DETERM] -= 5
        weight[Trait.RISK] += 5
    print("nothing about the hardware changed between the rows: only what the company cares about.")

    if flipped[0][1] != "CPU" or flipped[0][0] != 66 or flipped[1][0] != 58:
        print("ERROR: the small team ranking differs from the slide (CPU 66, FPGA 58)")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
