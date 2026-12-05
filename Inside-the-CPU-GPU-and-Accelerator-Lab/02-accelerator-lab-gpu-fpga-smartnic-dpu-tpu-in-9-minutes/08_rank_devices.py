#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 8: rank the devices (Python version of 08_rank_devices.cpp)

Run: python3 08_rank_devices.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# The tables and the score of slides 5 to 7.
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
    # The decision matrix of the episode: four workloads, six devices, 24 scores.
    for w in WORKLOADS:
        print(w.name)
        rank(w)
    print("\na gap of a few points is a tie: the matrix narrows the field, a benchmark decides.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
