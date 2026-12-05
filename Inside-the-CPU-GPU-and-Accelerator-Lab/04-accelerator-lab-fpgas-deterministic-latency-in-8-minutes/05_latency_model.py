#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 5: initiation interval (Python version of 05_latency_model.cpp)

Run: python3 05_latency_model.py
"""
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Pipeline:
    """Latency: depth times the clock period. The same for every item.
    Throughput: one item every II clocks once the pipeline is full."""

    depth: int
    period_ns: float
    ii: int


def latency_ns(p: Pipeline) -> float:
    return p.depth * p.period_ns


def items_per_sec(p: Pipeline) -> float:
    return 1e9 / (p.ii * p.period_ns)


def report(name: str, p: Pipeline) -> None:
    print(f"{name:<9}{p.depth:>6}{p.period_ns:>10.1f}{1000.0 / p.period_ns:>9.1f}{p.ii:>5}"
          f"{latency_ns(p):>12.1f}{items_per_sec(p) / 1e6:>14.1f}")


def main() -> int:
    shallow = Pipeline(4, 4.0, 1)  # 250 MHz: 16 ns, 250 M items per sec
    # 8 shorter stages at 500 MHz (2 ns): the same 16 ns, twice the rate
    deep = Pipeline(8, 2.0, 1)
    # II = 2, a stage that needs two clocks: half the throughput
    slow = Pipeline(4, 4.0, 2)

    print("a model with typical clock rates, not a measurement\n")
    print("pipeline  depth  period ns    MHz   II  latency ns  M items / s")
    report("shallow", shallow)
    report("deep", deep)
    report("slow", slow)

    # How long until N items are done: the fill (depth clocks) plus II clocks for every further item.
    # The clock count is integer math, as in the C++ (long long).
    n = 1000000
    print(f"\nclocks to finish {n} items: fill + (n - 1) x II")
    for name, p in (("shallow", shallow), ("deep", deep), ("slow", slow)):
        clocks = p.depth + (n - 1) * p.ii
        print(f"  {name:<9}{clocks:>9} clocks = {clocks * p.period_ns / 1e6:>7.1f} ms"
              f"   (the fill is {p.depth} clocks of them)")
    print("\nlatency depends on depth x period, throughput on II x period: two separate knobs")
    return 0


if __name__ == "__main__":
    sys.exit(main())
