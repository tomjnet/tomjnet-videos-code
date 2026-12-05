#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 6: a feed handler as four stages (Python version of 06_stages.cpp)

Run: python3 06_stages.py
"""
import sys
from dataclasses import dataclass

# Four stages of a feed handler, one clock each.
STAGE = ["parse", "filter", "book", "decide"]

WORK = [
    "decode the exchange packet into symbol, side, price, size",
    "keep it only if the symbol is on our watch list",
    "update the best bid and ask of that symbol",
    "compare with the strategy limit: send an order or not",
]


@dataclass(frozen=True)
class Reg:
    """The register in front of each stage: a valid bit plus the item."""

    valid: bool = False
    item: int = 0


def main() -> int:
    stage = [Reg() for _ in range(4)]  # what each stage holds in this cycle

    # An item enters only at stage 0 and nothing ever skips a stage,
    # so every item leaves exactly 4 clocks after it entered.
    # valid == False is a bubble: an empty slot that still moves along.

    print("a model of the hardware, clocked by a loop: one iteration is one clock edge\n")

    # One packet (item 7) arrives in cycle 1, then the wire is silent: bubbles follow it.
    entered = 0
    left = 0
    for cycle in range(1, 7):
        for i in range(3, 0, -1):  # every register takes its neighbour
            stage[i] = stage[i - 1]
        stage[0] = Reg(True, 7) if cycle == 1 else Reg()  # a packet, or a bubble
        if cycle == 1:
            entered = cycle

        cells = [f"{STAGE[i]}=" + (f"#{stage[i].item}" if stage[i].valid else "..") for i in range(4)]
        print(f"cycle {cycle}: " + "  ".join(cells))
        for i in range(4):
            if stage[i].valid:
                print(f"         item {stage[i].item} in {STAGE[i]}: {WORK[i]}")
        if stage[3].valid:
            left = cycle  # finishes at the end of this cycle

    latency = left - entered + 1
    print(f"\nitem 7 entered in cycle {entered} and finished in cycle {left}: {latency} clocks")
    print("no queue, no lock, no scheduler: the only way forward is one stage per clock")
    print(f"at a typical 250 MHz clock (4 ns) that is {latency * 4} ns, for this item and for every other one")
    return 0 if latency == 4 else 1


if __name__ == "__main__":
    sys.exit(main())
