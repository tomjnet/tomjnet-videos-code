#!/usr/bin/env python3
"""Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 8: sweep the batch size from 1 to 64 (Python version of 08_sweep.cpp)

Run: python3 08_sweep.py

A model, not a measurement: no device is touched, the latencies come out of the loop of slide 6.
Every parameter is here on top: edit, run and read your own table.
"""
import math
import random
import sys
from dataclasses import dataclass

Times = list[float]   # microseconds


@dataclass
class Device:
    fixed_us: float = 200.0     # launch plus PCIe crossings, per batch
    per_item_us: float = 10.0   # compute, per item


SECOND_RATE = 20000.0   # arrivals per second of the second sweep
ITEMS = 200000          # a multiple of 64, so every batch size uses every item
SEED = 8                # fixed: two runs and two languages do the same work


def service_us(d: Device, batch: int) -> float:
    return d.fixed_us + d.per_item_us * batch


def capacity(d: Device, batch: int) -> float:
    return batch * 1e6 / service_us(d, batch)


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
    """Random gaps around a fixed average rate; our own exponential instead of random.expovariate,
    so the draws match the C++ run."""
    rng = mt19937(SEED)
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


# the two functions of slide 7
def percentile(v: Times, p: float) -> float:
    s = sorted(v)
    rank = p * (len(s) - 1)
    return s[int(rank)]


def mean(v: Times) -> float:
    total = 0.0
    for x in v:              # left to right like std::accumulate (sum() compensates rounding since 3.12)
        total += x
    return total / len(v)


def sweep_again(dev: Device, rate: float) -> None:
    """The same sweep as main(), for another arrival rate, with the best row marked."""
    arrival = poisson_arrivals(rate, ITEMS)
    print("batch  capacity/s  util  mean ms  p99 ms")
    best = 0
    best_p99 = 0.0
    b = 1
    while b <= 64:
        lat = simulate(dev, b, arrival)
        util = rate / capacity(dev, b)
        p99 = percentile(lat, 0.99) / 1000.0
        note = "  overloaded: grows with the length of the run" if util >= 1.0 else ""
        print(f"{b:5d}  {capacity(dev, b):10.0f}  {util:4.2f}  {mean(lat) / 1000.0:7.2f}  {p99:6.2f}{note}")
        if util < 1.0 and (best == 0 or p99 < best_p99):
            best = b
            best_p99 = p99
        b *= 2
    print(f"best p99 at {rate:.0f} arrivals per second: batch {best} with {best_p99:.2f} ms")


def main() -> int:
    dev = Device()                       # 200 us fixed, 10 us per item
    rate = 4000.0                        # arrivals per second, random gaps
    arrival = poisson_arrivals(rate, 200000)
    print("batch  capacity/s  util  mean ms  p99 ms")
    b = 1
    while b <= 64:
        lat = simulate(dev, b, arrival)
        util = rate / capacity(dev, b)   # above 1: never catches up
        print(f"{b:5d}  {capacity(dev, b):10.0f}  {util:4.2f}  {mean(lat) / 1000.0:7.2f}  "
              f"{percentile(lat, 0.99) / 1000.0:6.2f}")
        b *= 2
    print("capacity climbs with every doubling; the p99 falls once (batch 1 sits at 84 percent\n"
          "utilization, on the hockey stick) and then climbs, because the batch fills slowly.\n")

    print(f"the same sweep at {SECOND_RATE:.0f} arrivals per second:")
    sweep_again(dev, SECOND_RATE)
    print("the sweet spot moved: the right batch size depends on the load, not on the datasheet.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
