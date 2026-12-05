#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 5: the devices as data (Python version of 05_device_profiles.cpp)

Run: python3 05_device_profiles.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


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

TRAIT_NAMES = ["programmability", "determinism", "throughput", "precision", "power", "ecosystem"]


def main() -> int:
    # The matrix, one row per device, exactly as it sits in the source.
    print(f"{'device':<9}" + "".join(f" {name:<15}" for name in TRAIT_NAMES))
    for d in DEVICES:
        print(f"{d.name:<9}" + "".join(f" {v:<15}" for v in d.trait))

    # Who leads each trait: every class wins something, nobody wins everything.
    print("\nstrongest per trait (score 5):")
    for t in range(TRAITS):
        leaders = "".join(f" {d.name}" for d in DEVICES if d.trait[t] == 5)
        print(f"  {TRAIT_NAMES[t]:<15}{leaders}")

    # The price of specialization: the sum of a row is about the same for everyone.
    print("\nsum of the six traits (the scores are typical, not a benchmark):")
    for d in DEVICES:
        print(f"  {d.name:<9} {sum(d.trait):>2} of {5 * TRAITS}")
    print("\nindexes by name, never by number: kDevices[2].trait[Determ] = "
          f"{DEVICES[2].trait[Trait.DETERM]} ({DEVICES[2].name})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
