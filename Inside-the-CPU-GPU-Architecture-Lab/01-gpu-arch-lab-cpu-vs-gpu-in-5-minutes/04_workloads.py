#!/usr/bin/env python3
"""CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 4: three shapes of work (Python version of 04_workloads.cpp)

Run: python3 04_workloads.py
"""
import sys
from dataclasses import dataclass
from enum import Enum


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


JOBS = [Workload("parse one request", Shape.SERIAL, 1, True),
        Workload("serve 64 requests", Shape.TASK_PARALLEL, 64, True),
        Workload("brighten a 1080p frame", Shape.DATA_PARALLEL, 2073600, False)]


def shape_name(s: Shape) -> str:
    return s.value


# What the shape means for the hardware: how many units of work can be in flight at the same time,
# and whether they can share one stream of instructions.
def shape_meaning(s: Shape) -> str:
    match s:
        case Shape.SERIAL:
            return "a chain: each step needs the result of the previous one"
        case Shape.TASK_PARALLEL:
            return "a few different jobs at the same time, own code path each"
        case Shape.DATA_PARALLEL:
            return "the same step on many independent items"
    return "unknown"


def main() -> int:
    print(f"{'workload':<24} {'shape':<14} {'items':>9} {'branchy':>8}")
    for w in JOBS:
        print(f"{w.name:<24} {shape_name(w.shape):<14} {w.items:9d} {'yes' if w.branchy else 'no':>8}")

    print()
    for w in JOBS:
        print(f"{shape_name(w.shape):<14} {shape_meaning(w.shape)}")

    # 1920 x 1080 pixels: where the item count of the frame comes from.
    print(f"\na 1080p frame has 1920 * 1080 = {1920 * 1080} independent pixels")
    print("next: 05_choose maps each workload to a processor, with a one line reason")
    return 0


if __name__ == "__main__":
    sys.exit(main())
