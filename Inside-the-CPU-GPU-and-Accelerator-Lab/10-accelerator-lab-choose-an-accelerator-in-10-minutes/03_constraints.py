#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 3: constraints before devices (Python version of 03_constraints.cpp)

Run: python3 03_constraints.py
"""
import sys
from dataclasses import dataclass


# Hard constraints first: a device that misses one is out.
@dataclass(frozen=True)
class Constraints:
    p99_budget_us: float     # end to end, wire to order
    msgs_per_sec: float      # the peak burst, not the average
    power_watts: float       # per server slot
    team_months: int         # experience with the toolchain
    months_to_market: int    # before the first production day
    need_counters: bool      # observability: per stage timestamps


# Market data feed handler: 50 us at p99, 2 million msgs per sec.
FEED = Constraints(50.0, 2.0e6, 150.0, 6, 9, True)


# What a candidate typically brings. Orders of magnitude, not measurements: replace them with
# the numbers of the parts you can really buy.
@dataclass(frozen=True)
class Candidate:
    name: str
    p99_floor_us: float   # best p99 this class of device typically reaches for one small message
    watts: float          # typical board or socket power
    ramp_months: int      # months until a new team ships on its toolchain
    has_counters: bool    # per stage timestamps and drop counters


CANDIDATES: list[Candidate] = [
    Candidate("CPU",        20.0, 120.0, 1, True),    # kernel bypass on pinned cores
    Candidate("GPU",       200.0, 300.0, 3, True),    # lookaside: PCIe round trip plus kernel launch plus batch
    Candidate("FPGA",        5.0,  60.0, 8, True),    # inline on the wire, fixed pipeline depth
    Candidate("SmartNIC",   15.0,  75.0, 4, True),    # inline match and action
    Candidate("DPU",        60.0, 100.0, 4, True),    # ARM cores on the card: flexible, not deterministic
    Candidate("TPU",      1000.0, 200.0, 6, False),   # tensor batches behind a compiler owned stack
]


def first_miss(d: Candidate, c: Constraints) -> str | None:
    """Every hard constraint is a yes or no question. The first "no" removes the device."""
    if d.p99_floor_us > c.p99_budget_us:
        return "misses the p99 budget"
    if d.watts > c.power_watts:
        return "exceeds the power per slot"
    if d.ramp_months > c.months_to_market:
        return "cannot ship in time"
    if c.need_counters and not d.has_counters:
        return "cannot be observed"
    return None


def main() -> int:
    print("constraints of the market data feed handler")
    print(f"  p99 budget        {FEED.p99_budget_us:8.1f} us, wire to order")
    print(f"  peak burst        {FEED.msgs_per_sec:8.0f} msgs per second")
    print(f"  power per slot    {FEED.power_watts:8.1f} W")
    print(f"  team experience   {FEED.team_months:8d} months with the toolchain")
    print(f"  time to market    {FEED.months_to_market:8d} months")
    print(f"  needs counters    {'yes' if FEED.need_counters else 'no':>8}")

    # The burst sets the pace: one message may use this much time before the queue starts to grow.
    ns_per_msg = 1.0e9 / FEED.msgs_per_sec
    print(f"\nat the peak one message arrives every {ns_per_msg:.0f} ns: a stage slower than that needs a queue,")
    print("and a queue is latency (episode 8).")

    print("\nhard gate, typical numbers per device class (not measurements)")
    survivors = 0
    for d in CANDIDATES:
        miss = first_miss(d, FEED)
        verdict = f"OUT: {miss}" if miss else "in"
        print(f"  {d.name:<9} p99 floor {d.p99_floor_us:7.1f} us  {d.watts:5.0f} W  "
              f"ramp {d.ramp_months:2d} months  {verdict}")
        if miss is None:
            survivors += 1
    print(f"{survivors} of {len(CANDIDATES)} devices survive the hard constraints; "
          "the fit gate of slide 6 sinks the others.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
