#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 6: four workloads, four sets of weights (Python version of 06_workload_weights.cpp)

Run: python3 06_workload_weights.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# The device table of slide 5.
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


def main() -> int:
    bad_rows = 0
    print(f"{'workload':<17} Prog Determ Thru Prec Power Eco  sum")
    for w in WORKLOADS:
        total = sum(w.weight)
        print(f"{w.name:<17}" + "".join(f" {v:>4}" for v in w.weight) + f"  {total:>3}")
        if total != 100:
            bad_rows += 1                    # the score of slide 7 relies on it

    # The fit: which devices can run the workload at all.
    print("\nfit per device (0 cannot run it, 5 built for it):")
    print(f"{'':<17}" + "".join(f" {d.name:<8}" for d in DEVICES))
    for w in WORKLOADS:
        print(f"{w.name:<17}" + "".join(f" {v:<8}" for v in w.fit))
    for w in WORKLOADS:
        for i, d in enumerate(DEVICES):
            if w.fit[i] == 0:
                print(f"  out before any score: {d.name} for {w.name}")

    if bad_rows != 0:
        print(f"\n{bad_rows} rows do not add up to 100: fix the weights")
        return 1
    print("\nevery row adds up to 100. The weights are yours: edit them and run again.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
