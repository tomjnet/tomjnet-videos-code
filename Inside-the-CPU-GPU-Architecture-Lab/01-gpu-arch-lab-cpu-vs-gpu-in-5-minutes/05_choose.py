#!/usr/bin/env python3
"""CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 5: map each workload to a processor (Python version of 05_choose.cpp)

Run: python3 05_choose.py
"""
import sys
from dataclasses import dataclass
from enum import Enum


# From slide 4: the description of a workload.
class Shape(Enum):
    SERIAL = "serial"
    TASK_PARALLEL = "task parallel"
    DATA_PARALLEL = "data parallel"


@dataclass(frozen=True)
class Workload:
    name: str
    shape: Shape
    items: int       # independent pieces of work
    branchy: bool    # control flow depends on the data


@dataclass(frozen=True)
class Choice:
    processor: str
    reason: str


def choose(w: Workload) -> Choice:
    if w.shape == Shape.SERIAL:
        return Choice("CPU, one core", "a chain of steps: latency helps")
    if w.shape == Shape.TASK_PARALLEL:
        return Choice("CPU cores", "different code and branches per task")
    if w.items < 160000:          # break even of the slide 3 model
        return Choice("CPU cores", "copy and launch cost more than the gain")
    if w.branchy:
        return Choice("CPU cores", "threads disagree, execution units idle")
    return Choice("GPU", "same step on many items: throughput")


# Seven workloads: the three of slide 4 plus four that exercise every line of choose().
# Add your own row and see if you agree with the answer.
TABLE = [
    Workload("parse one request",       Shape.SERIAL,        1,       True),
    Workload("walk a linked list",      Shape.SERIAL,        1,       True),
    Workload("serve 64 requests",       Shape.TASK_PARALLEL, 64,      True),
    Workload("compile 16 source files", Shape.TASK_PARALLEL, 16,      True),
    Workload("scale 200 prices",        Shape.DATA_PARALLEL, 200,     False),
    Workload("parse 1M log lines",      Shape.DATA_PARALLEL, 1000000, True),
    Workload("brighten a 1080p frame",  Shape.DATA_PARALLEL, 2073600, False),
]


def shape_name(s: Shape) -> str:
    return s.value


def main() -> int:
    print(f"{'workload':<25} {'shape':<14} {'items':>9} {'branchy':>8}   {'processor':<14} reason")
    on_gpu = 0
    for w in TABLE:
        c = choose(w)
        branchy = "yes" if w.branchy else "no"
        print(f"{w.name:<25} {shape_name(w.shape):<14} {w.items:9d} {branchy:>8}   {c.processor:<14} {c.reason}")
        if c.processor.startswith("G"):
            on_gpu += 1
    print(f"\n{on_gpu} of {len(TABLE)} workloads go to the GPU: large, uniform and independent work only")
    print("the threshold is the break even of the slide 3 model, not a measurement: tune it on your machine")
    return 0


if __name__ == "__main__":
    sys.exit(main())
