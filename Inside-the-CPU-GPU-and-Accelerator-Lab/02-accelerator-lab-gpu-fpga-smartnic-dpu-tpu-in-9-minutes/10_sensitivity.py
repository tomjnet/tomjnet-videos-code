#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 10: the weights are yours (Python version of 10_sensitivity.cpp)

Run: python3 10_sensitivity.py
"""
import sys
from dataclasses import dataclass, replace
from enum import IntEnum


# The tables, the score and the ranking of slides 5 to 8.
# Six traits, scored 1 (weak) to 5 (strong). General, not a benchmark.
class Trait(IntEnum):
    PROG = 0
    DETERM = 1
    THRU = 2
    PREC = 3
    POWER = 4
    ECO = 5


TRAITS = len(Trait)


@dataclass(frozen=True)
class Device:
    name: str
    trait: tuple[int, ...]


DEVICES: list[Device] = [
    #                   Prog Determ Thru Prec Power Eco
    Device("CPU",      (5,   3,     2,   5,   2,    5)),
    Device("GPU",      (4,   2,     5,   4,   3,    5)),
    Device("FPGA",     (2,   5,     4,   5,   4,    2)),
    Device("SmartNIC", (3,   4,     4,   2,   4,    3)),
    Device("DPU",      (4,   3,     4,   3,   3,    3)),
    Device("TPU",      (2,   3,     5,   2,   5,    3)),
]


# Weights: what the workload cares about. Each row adds up to 100.
@dataclass(frozen=True)
class Workload:
    name: str
    weight: tuple[int, ...]  # Prog Determ Thru Prec Power Eco
    fit: tuple[int, ...]     # per device: 0 cannot run it


WORKLOADS: list[Workload] = [
    Workload("image inference",  (10,  5, 35, 10, 20, 20), (3, 5, 3, 0, 1, 5)),
    Workload("packet filtering", (10, 30, 30,  0, 15, 15), (3, 1, 5, 5, 5, 0)),
    Workload("risk calculation", (25,  5, 25, 25,  5, 15), (4, 5, 3, 0, 1, 1)),
    Workload("compression",      (20, 10, 30,  5, 20, 15), (4, 3, 4, 2, 4, 0)),
]


def score(d: Device, w: Workload, device: int) -> int:
    """Score 0 to 100: weighted traits, gated by the fit.
    Six multiplies per device: the cost is thinking, not compute."""
    base = sum(w.weight[t] * d.trait[t] for t in range(TRAITS))  # at most 100 * 5 = 500
    # Integer division (//) like the C++ int math, so every score matches the C++ run.
    return base * w.fit[device] // 25                            # fit 0 erases the device


def rank(w: Workload) -> None:
    """One workload: score the six devices, print the winner first."""
    rows = [(score(d, w, i), d.name) for i, d in enumerate(DEVICES)]
    # sorted() is stable like std::stable_sort: ties keep table order
    rows = sorted(rows, key=lambda row: row[0], reverse=True)
    for points, name in rows:
        print(f"  {name:<9} {points:>3}")


def main() -> int:
    print(f"{WORKLOADS[0].name} (data center weights)")
    rank(WORKLOADS[0])

    # The weights are yours. Same workload, a different product:
    # image inference in a battery powered camera at the edge.
    edge = replace(WORKLOADS[0],
                   name="image inference, edge camera",
                   weight=(5, 25, 15, 5, 40, 10))  # Determ and Power now lead
    print(f"\n{edge.name}")
    rank(edge)                                      # TPU 80, GPU 67, FPGA 48

    # Data center weights gave GPU 85, TPU 78: the winner flipped.
    # A gap of a few points is a tie: measure both before you buy.

    # One more product: compression for a small team that only knows C++.
    team = replace(WORKLOADS[3],
                   name="compression, small C++ team",
                   weight=(50, 5, 20, 5, 5, 15))    # Prog leads: time to market first
    print(f"\n{team.name}")
    rank(team)                                      # the plain CPU takes first place
    print("\nsame devices, same scores, different priorities: argue about the weights first.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
