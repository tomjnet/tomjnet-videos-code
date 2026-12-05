#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 7: clock the pipeline cycle by cycle (Python version of 07_clock.cpp)

Run: python3 07_clock.py
"""
import sys
from dataclasses import dataclass

STAGE = ["parse", "filter", "book", "decide"]


@dataclass(frozen=True)
class Reg:
    valid: bool = False
    item: int = 0


def tick(stage: list[Reg], new_input: Reg) -> None:
    """One clock edge: every register takes its neighbour's value."""
    for i in range(3, 0, -1):  # back first
        stage[i] = stage[i - 1]
    stage[0] = new_input  # a new item enters


def print_header() -> None:
    print("cycle" + "".join(f"{name:>8}" for name in STAGE) + "   out")


def print_cycle(cycle: int, stage: list[Reg]) -> None:
    line = f"{cycle:>5}"
    for reg in stage:
        if reg.valid:
            line += f"{'#':>7}{reg.item}"
        else:
            line += f"{'..':>8}"  # empty: still filling, or a bubble
    if stage[3].valid:
        line += f"   item {stage[3].item} done"
    print(line)


def main() -> int:
    stage = [Reg() for _ in range(4)]
    done = 0

    print("run 1: one item per clock")
    print_header()
    for cycle in range(1, 9):
        tick(stage, Reg(True, cycle))  # one item per clock
        print_cycle(cycle, stage)  # who is in which stage
        if stage[3].valid:  # leaves at this edge
            done += 1
    # Cycles 1 to 3: filling. Cycle 4 on: one result per clock.
    print(f"8 cycles, {done} results: 3 cycles of fill, then one result per clock\n")
    ok = done == 5

    # Run 2: no packet arrives in cycle 3, so a bubble enters and travels through like any item.
    # Every item records the cycle it entered; the latency must be 4 clocks for all of them.
    print("run 2: no input in cycle 3, a bubble travels through")
    print_header()
    pipe = [Reg() for _ in range(4)]
    entered: dict[int, int] = {}
    next_item = 1
    worst = 0
    best = 99
    results = 0
    for cycle in range(1, 11):
        packet = cycle != 3 and cycle <= 7  # the wire is silent in cycle 3 and after 7
        new_input = Reg()
        if packet:
            new_input = Reg(True, next_item)
            entered[next_item] = cycle
            next_item += 1
        tick(pipe, new_input)
        print_cycle(cycle, pipe)
        if pipe[3].valid:
            latency = cycle - entered[pipe[3].item] + 1  # clocks from entering to finishing
            worst = max(worst, latency)
            best = min(best, latency)
            results += 1
    print(f"{results} results, latency best {best} and worst {worst} clocks: the bubble delayed nobody")
    print(f"at a typical 4 ns clock: {worst * 4} ns for every item, 250 million items per second when the input is busy")
    ok = ok and results == 6 and best == 4 and worst == 4
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
