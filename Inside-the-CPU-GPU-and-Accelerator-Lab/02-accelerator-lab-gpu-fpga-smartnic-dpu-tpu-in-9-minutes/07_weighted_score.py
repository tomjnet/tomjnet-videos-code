#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 7: the weighted score (Python version of 07_weighted_score.cpp)

Run: python3 07_weighted_score.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# The tables of slides 5 and 6.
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


def main() -> int:
    # Packet filtering shows why the fit gates the sum: look at the TPU row.
    w = WORKLOADS[1]
    print(w.name)
    print(f"  {'device':<9} {'base':>5} {'fit':>4} {'score':>6}")
    bases = [0] * len(DEVICES)
    for i, d in enumerate(DEVICES):
        bases[i] = sum(w.weight[t] * d.trait[t] for t in range(TRAITS))
        print(f"  {d.name:<9} {bases[i]:>5} {w.fit[i]:>4} {score(d, w, i):>6}")
    print(f"\nwithout the fit, the TPU (base {bases[5]}) would tie the FPGA "
          f"(base {bases[2]}) for packets.")

    # The scale: a perfect device with a perfect fit scores exactly 100.
    perfect = Device("perfect", (5, 5, 5, 5, 5, 5))
    any_fit = Workload("any", (10, 30, 30, 0, 15, 15), (5, 5, 5, 5, 5, 5))
    no_fit = Workload("none", any_fit.weight, (0, 0, 0, 0, 0, 0))
    top = score(perfect, any_fit, 0)
    print(f"perfect device, fit 5: {top}. Same device, fit 0: {score(perfect, no_fit, 0)}.")
    return 0 if top == 100 else 1


if __name__ == "__main__":
    sys.exit(main())
