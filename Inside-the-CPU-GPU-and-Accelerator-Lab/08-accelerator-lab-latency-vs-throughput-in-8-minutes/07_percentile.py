#!/usr/bin/env python3
"""Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 7: p99, not the mean (Python version of 07_percentile.cpp)

Run: python3 07_percentile.py

A model, not a measurement. Two data sets: the 99 plus 1 example of the slide, then the latencies of the
batch simulation (batch of 1 at 4000 arrivals per second), where the queue builds a real tail.
"""
import math
import random
import sys
from dataclasses import dataclass

Times = list[float]   # microseconds


def percentile(v: Times, p: float) -> float:
    """p99: 99 of every 100 items finish at or under this latency."""
    s = sorted(v)                                # sorts a copy, like the by value parameter of the C++
    rank = p * (len(s) - 1)
    return s[int(rank)]                          # int() truncates like static_cast<size_t>


def mean(v: Times) -> float:
    """The mean hides the tail: 99 items at 1 ms plus one at 100 ms
    average about 2 ms, a latency that no item ever saw."""
    total = 0.0
    for x in v:                                  # left to right like std::accumulate; sum() compensates
        total += x                               # rounding since Python 3.12 and could differ in the last digit
    return total / len(v)


@dataclass
class Device:
    fixed_us: float = 200.0     # launch plus PCIe crossings, per batch
    per_item_us: float = 10.0   # compute, per item


def service_us(d: Device, batch: int) -> float:
    return d.fixed_us + d.per_item_us * batch


def mt19937(seed: int) -> random.Random:
    """A generator that returns the numbers of std::mt19937(seed).

    Python's random module runs the same Mersenne Twister but seeds it another way (init_by_array).
    Here the state is seeded like std::mt19937 (init_genrand) and handed over with setstate, so
    getrandbits(32) returns exactly the 32 bit numbers of the C++ run, at C speed.
    """
    mt = [seed & 0xFFFFFFFF]
    for i in range(1, 624):
        prev = mt[i - 1]
        mt.append((1812433253 * (prev ^ (prev >> 30)) + i) & 0xFFFFFFFF)
    rng = random.Random()
    rng.setstate((3, tuple(mt + [624]), None))   # position 624: the first draw regenerates the state
    return rng


def poisson_arrivals(per_second: float, count: int) -> Times:
    """Random gaps around a fixed average rate; our own exponential, so every toolchain does the same work."""
    rng = mt19937(8)
    a: Times = []
    t = 0.0
    mean_gap_us = 1e6 / per_second
    for _ in range(count):
        u = (rng.getrandbits(32) + 0.5) / 4294967296.0   # inside (0, 1)
        t += -math.log(u) * mean_gap_us
        a.append(t)
    return a


def simulate(d: Device, b: int, arrival: Times) -> Times:
    """The loop of slide 6."""
    latency = [0.0] * len(arrival)
    free_at = 0.0
    for i in range(0, len(arrival) - b + 1, b):
        full = arrival[i + b - 1]
        start = max(full, free_at)
        free_at = start + service_us(d, b)
        for k in range(b):
            latency[i + k] = free_at - arrival[i + k]
    return latency


def report(title: str, v: Times) -> None:
    print(f"{title} ({len(v)} items)")
    print(f"  mean   {mean(v):9.1f} us")
    print(f"  median {percentile(v, 0.50):9.1f} us")
    print(f"  p99    {percentile(v, 0.99):9.1f} us")
    print(f"  p99.9  {percentile(v, 0.999):9.1f} us")
    print(f"  max    {percentile(v, 1.0):9.1f} us")


def main() -> int:
    # the example of the slide: 99 items at 1 ms and one at 100 ms
    example = [1000.0] * 99
    example.append(100000.0)
    report("99 items at 1 ms plus one at 100 ms", example)
    print("  the mean, about 2 ms, is a latency no item saw; the median says 1 ms.\n"
          "  with 100 samples the outlier is the max and nothing else: p99.9 needs thousands of samples\n")

    # a real tail: batch of 1 at 84 percent utilization, 200000 items
    dev = Device()
    lat = simulate(dev, 1, poisson_arrivals(4000.0, 200000))
    report("simulation, batch 1, 4000 arrivals per second", lat)
    print(f"  an idle device answers in {service_us(dev, 1):.0f} us; the queue pushes the p99 to "
          f"{percentile(lat, 0.99) / percentile(lat, 0.50):.1f}x the median\n")

    # fan out: a request that needs n calls is as slow as its slowest call
    print("fan out: chance that a request with n calls meets at least one call above the p99")
    for n in (1, 10, 100):
        print(f"  n = {n:3d}: {100.0 * (1.0 - math.pow(0.99, n)):5.1f}%")
    return 0


if __name__ == "__main__":
    sys.exit(main())
