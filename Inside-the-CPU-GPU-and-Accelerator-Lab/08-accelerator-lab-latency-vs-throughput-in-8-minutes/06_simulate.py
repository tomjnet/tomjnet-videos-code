#!/usr/bin/env python3
"""Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 6: the simulation: one loop, two waits (Python version of 06_simulate.cpp)

Run: python3 06_simulate.py

A model, not a measurement: arrival times go in, one latency per item comes out. No threads, no device,
no timers. Regular arrivals here, so each of the two waits can be seen alone; 08_sweep uses random gaps.
"""
import sys
from dataclasses import dataclass

Times = list[float]   # microseconds


@dataclass
class Device:
    fixed_us: float = 200.0     # launch plus PCIe crossings, per batch
    per_item_us: float = 10.0   # compute, per item


def service_us(d: Device, batch: int) -> float:
    return d.fixed_us + d.per_item_us * batch


def simulate(d: Device, b: int, arrival: Times) -> Times:
    latency = [0.0] * len(arrival)
    free_at = 0.0                                # device busy until
    for i in range(0, len(arrival) - b + 1, b):
        full = arrival[i + b - 1]                # wait 1: batch fills
        start = max(full, free_at)               # wait 2: busy device
        free_at = start + service_us(d, b)       # the whole batch runs
        for k in range(b):                       # all finish together
            latency[i + k] = free_at - arrival[i + k]
    return latency                               # microseconds each


def regular_arrivals(gap_us: float, count: int) -> Times:
    """Regular arrivals, one every gap_us: the picture of slide 4."""
    return [gap_us * i for i in range(count)]


def show(title: str, arrival: Times, latency: Times, count: int) -> None:
    print(f"{title}\n  item  arrives us  latency us")
    for i in range(count):
        print(f"  {i + 1:4d}  {arrival[i]:10.0f}  {latency[i]:10.0f}")


def main() -> int:
    dev = Device()

    # slide 4: batch of 8, one arrival every 250 us. Item 1 waits 1750 us to fill, then 280 us of service.
    slow = regular_arrivals(250.0, 16)
    show("batch of 8, one arrival every 250 us (wait 1 dominates: the batch fills slowly)",
         slow, simulate(dev, 8, slow), 8)

    # the same arrivals with a batch of 1: every item pays 210 us and the device idles in between
    show("\nbatch of 1, same arrivals (no wait at all: 200 us fixed + 10 us)", slow, simulate(dev, 1, slow), 4)

    # arrivals faster than batch 1 can serve (one every 100 us against 210 us of service): wait 2 grows
    fast = regular_arrivals(100.0, 16)
    show("\nbatch of 1, one arrival every 100 us (wait 2 dominates: busy device, the queue grows)",
         fast, simulate(dev, 1, fast), 8)

    # the batch of 8 absorbs that rate: 280 us of service for every 800 us of arrivals
    show("\nbatch of 8, one arrival every 100 us (the batch keeps up)", fast, simulate(dev, 8, fast), 8)
    return 0


if __name__ == "__main__":
    sys.exit(main())
