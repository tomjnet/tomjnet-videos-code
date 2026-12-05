#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 6: weights for a market data feed handler (Python version of 06_feed_handler_weights.cpp)

Run: python3 06_feed_handler_weights.py
"""
import sys
from dataclasses import dataclass

# The traits and the devices of slide 5.
TRAIT_NAMES = [
    "programmability", "determinism", "throughput", "precision flexibility",
    "power efficiency", "ecosystem", "cost", "delivery risk",
]
DEVICE_NAMES = ["CPU", "GPU", "FPGA", "SmartNIC", "DPU", "TPU"]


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

FIT_WHY = [
    "kernel bypass on pinned cores does this today",
    "lookaside over PCIe, wants batches: the wrong shape",
    "inline feed handlers are what trading firms build on it",
    "inline filtering and steering, less room for logic",
    "ARM cores on the card: works, without fixed latency",
    "no tensor work in a feed: cannot run it",
]


def main() -> int:
    print(f"{FEED_HANDLER.name}: weights")
    total = 0
    for name, w in zip(TRAIT_NAMES, FEED_HANDLER.weight):
        bar = "#" * ((w + 4) // 5)   # one mark per started 5 points, as the C++ loop draws it
        print(f"  {name:<22} {w:3d}  {bar}")
        total += w
    print(f"  {'total':<22} {total:3d}")

    print("\nfit gate per device, 0 cannot run it, 5 built for it")
    for name, fit, why in zip(DEVICE_NAMES, FEED_HANDLER.fit, FIT_WHY):
        print(f"  {name:<9} {fit}  {why}")
    print("\nthe weights are an opinion about the product, written down so it can be argued with.")

    if total != 100:   # a row that does not add up to 100 breaks the 0 to 100 scale
        print(f"ERROR: the weights add up to {total}, not 100")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
