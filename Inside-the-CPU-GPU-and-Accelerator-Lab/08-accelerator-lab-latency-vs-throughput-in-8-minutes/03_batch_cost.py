#!/usr/bin/env python3
"""Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 3: batching buys throughput (Python version of 03_batch_cost.cpp)

Run: python3 03_batch_cost.py

A model, not a measurement: no device is touched. The two numbers of Device are typical orders of
magnitude (a launch plus two PCIe crossings, a small kernel per item). Edit them and run again.
"""
import sys
from dataclasses import dataclass


@dataclass
class Device:
    fixed_us: float = 200.0     # launch plus PCIe crossings, per batch
    per_item_us: float = 10.0   # compute, per item


def service_us(d: Device, batch: int) -> float:
    """One batch pays the fixed part once: that is the whole trick."""
    return d.fixed_us + d.per_item_us * batch


def capacity(d: Device, batch: int) -> float:
    """Peak items per second: rises with every larger batch."""
    return batch * 1e6 / service_us(d, batch)


def main() -> int:
    dev = Device()
    print(f"device model: {dev.fixed_us:.0f} us fixed per batch, {dev.per_item_us:.0f} us per item\n")
    print("batch  service us  us per item  fixed share  capacity items/s")
    b = 1
    while b <= 64:
        svc = service_us(dev, b)
        share = 100.0 * dev.fixed_us / svc
        print(f"{b:5d}  {svc:10.0f}  {svc / b:11.1f}  {share:10.0f}%  {capacity(dev, b):16.0f}")
        b *= 2
    print(f"\nbatch 64 against batch 1: {capacity(dev, 64) / capacity(dev, 1):.1f}x the capacity, "
          "from the same device")
    print(f"the limit is 1e6 / per_item_us = {1e6 / dev.per_item_us:.0f} items/s: "
          "there the fixed cost is fully amortized")
    print("this table says nothing about how long one item waits: see 06_simulate")
    return 0


if __name__ == "__main__":
    sys.exit(main())
