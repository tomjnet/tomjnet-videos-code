#!/usr/bin/env python3
"""Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 10: deadlines, pipeline depth and backpressure (Python version of 10_deadline_batch.cpp)

Run: python3 10_deadline_batch.py

A model, not a measurement. Part 1: a batch that launches when it is full or when its oldest item hits a
deadline, against the fixed batches of slide 8. Part 2: an overloaded device behind an unbounded queue and
behind a bounded one that rejects when it is full (backpressure).
"""
import math
import random
import sys
from collections import deque
from dataclasses import dataclass

Times = list[float]   # microseconds


@dataclass
class Device:
    fixed_us: float = 200.0     # launch plus PCIe crossings, per batch
    per_item_us: float = 10.0   # compute, per item


ITEMS = 200000
SEED = 8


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
    """The loop of slide 6: fixed batch, unbounded queue."""
    latency = [0.0] * len(arrival)
    free_at = 0.0
    for i in range(0, len(arrival) - b + 1, b):
        full = arrival[i + b - 1]
        start = max(full, free_at)
        free_at = start + service_us(d, b)
        for k in range(b):
            latency[i + k] = free_at - arrival[i + k]
    return latency


def percentile(v: Times, p: float) -> float:
    s = sorted(v)
    rank = p * (len(s) - 1)
    return s[int(rank)]


def mean(v: Times) -> float:
    total = 0.0
    for x in v:              # left to right like std::accumulate (sum() compensates rounding since 3.12)
        total += x
    return total / len(v)


def simulate_deadline(d: Device, max_batch: int, deadline_us: float, arrival: Times) -> tuple[Times, float]:
    """Part 1: the lines of the slide, inside the loop that walks the arrivals.

    Returns the latencies and the mean batch size (an out parameter in the C++)."""
    n = len(arrival)
    latency = [0.0] * n
    free_at = 0.0
    i = 0
    batches = 0
    while i < n:
        # Launch when the batch is full or the oldest item hits the deadline
        launch = max(arrival[i] + deadline_us, free_at)
        j = i
        while j < n and j - i < max_batch and arrival[j] <= launch:
            j += 1
        if j - i == max_batch:                        # filled early: go now
            launch = max(arrival[j - 1], free_at)
        free_at = launch + service_us(d, j - i)
        # A full queue pushes back on the producer: it never grows unbounded

        for k in range(i, j):
            latency[k] = free_at - arrival[k]
        i = j
        batches += 1
    return latency, n / batches


def simulate_bounded(d: Device, b: int, max_queue: int, arrival: Times) -> tuple[Times, int]:
    """Part 2: fixed batch b behind a queue of at most max_queue waiting items. An item that arrives while
    the queue is full is rejected (the producer is told to slow down); only accepted items get a latency.

    Returns the latencies and the rejected count (an out parameter in the C++)."""
    latency: Times = []
    waiting: deque[float] = deque()
    n = len(arrival)
    nxt = 0
    free_at = 0.0
    rejected = 0
    while True:
        while len(waiting) < b and nxt < n:          # room is guaranteed here
            waiting.append(arrival[nxt])
            nxt += 1
        if len(waiting) < b:                          # arrivals ran out
            break
        launch = max(waiting[b - 1], free_at)
        while nxt < n and arrival[nxt] <= launch:     # nothing leaves the queue before the launch
            if len(waiting) < max_queue:
                waiting.append(arrival[nxt])
            else:
                rejected += 1
            nxt += 1
        free_at = launch + service_us(d, b)
        for _ in range(b):
            latency.append(free_at - waiting.popleft())
    return latency, rejected


def main() -> int:
    dev = Device()
    max_batch = 64
    deadline_us = 500.0

    print(f"part 1: batch of up to {max_batch} with a deadline of {deadline_us:.0f} us, against fixed batches")
    for rate in (4000.0, 20000.0):
        arrival = poisson_arrivals(rate, ITEMS)
        print(f"\n  {rate:.0f} arrivals per second\n  policy            mean batch  mean ms  p99 ms")
        for b in (1, 8, 64):
            lat = simulate(dev, b, arrival)
            overloaded = rate >= capacity(dev, b)
            note = "  overloaded" if overloaded else ""
            print(f"  fixed batch {b:<4d}  {b:10d}  {mean(lat) / 1000.0:7.2f}  "
                  f"{percentile(lat, 0.99) / 1000.0:6.2f}{note}")
        lat, mean_batch = simulate_deadline(dev, max_batch, deadline_us, arrival)
        print(f"  deadline {deadline_us:4.0f} us  {mean_batch:10.1f}  {mean(lat) / 1000.0:7.2f}  "
              f"{percentile(lat, 0.99) / 1000.0:6.2f}")
    print("\n  the deadline picks the batch size by itself: small under light load, larger under heavy load,\n"
          "  and no item waits for a batch that fills slowly.")

    print(f"\npart 2: batch 4 at 20000 arrivals per second, capacity {capacity(dev, 4):.0f} per second: overloaded")
    arrival = poisson_arrivals(20000.0, ITEMS)
    unbounded = simulate(dev, 4, arrival)
    print(f"  unbounded queue:        rejected {0.0:5.1f}%  p99 {percentile(unbounded, 0.99) / 1000.0:9.2f} ms  "
          "(grows with the length of the run)")
    for depth in (16, 64, 256):
        lat, rejected = simulate_bounded(dev, 4, depth, arrival)
        print(f"  queue of at most {depth:4d}:  rejected {100.0 * rejected / len(arrival):5.1f}%  "
              f"p99 {percentile(lat, 0.99) / 1000.0:9.2f} ms")
    print("  the bound is a latency budget: depth / batch x service time is the longest wait an accepted\n"
          "  item can see. The rejected share is the overload itself, made visible to the producer.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
