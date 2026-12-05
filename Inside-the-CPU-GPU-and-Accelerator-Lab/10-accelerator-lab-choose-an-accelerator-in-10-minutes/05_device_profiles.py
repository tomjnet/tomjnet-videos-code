#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 5: the scorecard: eight criteria (Python version of 05_device_profiles.cpp)

Run: python3 05_device_profiles.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# Episode 2 traits plus Cost and Risk, 1 (weak) to 5 (strong).
class Trait(IntEnum):
    PROG = 0
    DETERM = 1
    THRU = 2
    PREC = 3
    POWER = 4
    ECO = 5
    COST = 6
    RISK = 7


TRAITS = len(Trait)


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

TRAIT_NAMES = [
    "programmability", "determinism", "throughput", "precision flexibility",
    "power efficiency", "ecosystem", "cost (5 is cheap)", "delivery risk (5 is safe)",
]


def main() -> int:
    print("device profiles, 1 weak to 5 strong: general and fair, not a benchmark\n")
    print(f"{'trait':<27}" + "".join(f"{d.name:>9}" for d in DEVICES) + "   best")
    for t in range(TRAITS):
        best = 0
        for i, d in enumerate(DEVICES):
            if d.trait[t] > DEVICES[best].trait[t]:
                best = i   # ties keep the table order
        row = "".join(f"{d.trait[t]:9d}" for d in DEVICES)
        print(f"{TRAIT_NAMES[t]:<27}{row}   {DEVICES[best].name}")

    # No device leads everywhere: that is why the weights of the workload decide, not the table.
    print("\nunweighted totals (every trait counted the same, which no real workload does)")
    for d in DEVICES:
        print(f"  {d.name:<9} {sum(d.trait):2d} of {5 * TRAITS}")
    print("Cost and Risk are new in this episode: the CPU scores 5 on both, the FPGA and the TPU 2.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
