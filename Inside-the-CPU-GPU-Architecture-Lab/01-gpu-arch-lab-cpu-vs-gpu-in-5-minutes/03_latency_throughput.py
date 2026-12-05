#!/usr/bin/env python3
"""CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 3: more cores are not a faster cpu (Python version of 03_latency_throughput.cpp)

Run: python3 03_latency_throughput.py
"""
import sys
from dataclasses import dataclass, replace


@dataclass(frozen=True)
class Processor:
    name: str
    step_ns: float   # one unit works on one item
    units: int       # items in flight at the same time
    trip_ns: float   # fixed cost to reach it: copy plus launch


def finish_ns(p: Processor, items: int) -> float:
    waves = (items + p.units - 1) // p.units     # rounds up; integer math, as in the C++ long division
    return p.trip_ns + waves * p.step_ns


CPU = Processor("CPU", 1.0, 8, 0.0)              # few, fast
GPU = Processor("GPU", 4.0, 4096, 20000.0)       # many, slower


# Every number above is a parameter of the model, not a measurement: change them and run again.
def print_processor(p: Processor) -> None:
    print(f"  {p.name:<4} step {p.step_ns:4.1f} ns   units {p.units:5d}   trip {p.trip_ns:8.1f} ns")


def main() -> int:
    print("the model: finish = trip + waves * step, waves = items / units rounded up")
    print_processor(CPU)
    print_processor(GPU)

    # Latency is the first row (one item); throughput is what decides the last rows.
    sizes = [1, 64, 4096, 160000, 1000000, 2073600]
    print(f"\n{'items':>10} {'CPU finish ns':>14} {'GPU finish ns':>14}   first to finish")
    for items in sizes:
        c = finish_ns(CPU, items)
        g = finish_ns(GPU, items)
        winner = CPU.name if c <= g else GPU.name
        print(f"{items:10d} {c:14.1f} {g:14.1f}   {winner}")

    # The break even size: the smallest item count where the GPU of the model finishes first.
    break_even = 1
    while finish_ns(CPU, break_even) <= finish_ns(GPU, break_even):
        break_even += CPU.units
    print(f"\nbreak even of this model: about {break_even} items")

    # More units do not help one thread: give the GPU ten times the units and ask for one item again.
    wider = replace(GPU, name="GPU10", units=GPU.units * 10)
    print(f"one item on {GPU.units} units: {finish_ns(GPU, 1):.1f} ns, on {wider.units} units: "
          f"{finish_ns(wider, 1):.1f} ns (no change: latency is step plus trip)")
    cpu_rate = 2073600.0 / finish_ns(CPU, 2073600) * 1000.0
    gpu_rate = 2073600.0 / finish_ns(GPU, 2073600) * 1000.0
    print(f"throughput at 2073600 items: CPU {cpu_rate:.0f}, GPU {gpu_rate:.0f} items per microsecond (model)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
