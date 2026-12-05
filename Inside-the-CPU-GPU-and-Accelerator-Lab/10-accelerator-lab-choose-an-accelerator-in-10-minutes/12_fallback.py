#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 12: fallback paths and observability (Python version of 12_fallback.cpp)

Run: python3 12_fallback.py
"""
import sys
from dataclasses import dataclass
from enum import Enum


# The constraints of slide 3.
@dataclass(frozen=True)
class Constraints:
    p99_budget_us: float     # end to end, wire to order
    msgs_per_sec: float      # the peak burst, not the average
    power_watts: float       # per server slot
    team_months: int         # experience with the toolchain
    months_to_market: int    # before the first production day
    need_counters: bool      # observability: per stage timestamps


FEED = Constraints(50.0, 2.0e6, 150.0, 6, 9, True)


# The runner up stays alive as the fallback path.
@dataclass(frozen=True)
class Health:
    link_up: bool
    p99_us: float
    dropped: int


class Path(Enum):
    DEVICE = "device"
    CPU_FALLBACK = "CPU fallback"


def choose(h: Health, c: Constraints) -> Path:
    if not h.link_up:
        return Path.CPU_FALLBACK
    if h.dropped > 0:
        return Path.CPU_FALLBACK
    if h.p99_us > c.p99_budget_us:
        return Path.CPU_FALLBACK
    return Path.DEVICE   # counters decide, not hope
# No counters on the device means no way to call choose():
# observability is a selection criterion, not an afterthought.


# One trading day as the counters of the device report it, one sample per interval. A model:
# the numbers are typical, the point is which counter trips the switch.
@dataclass(frozen=True)
class Tick:
    what: str
    health: Health


DAY: list[Tick] = [
    Tick("market open, burst",           Health(True,  31.0, 0)),
    Tick("steady trading",               Health(True,  24.0, 0)),
    Tick("p99 drifts over the budget",   Health(True,  58.0, 0)),
    Tick("back inside the budget",       Health(True,  27.0, 0)),
    Tick("ring overflow, messages lost", Health(True,  29.0, 412)),
    Tick("counters cleared after a fix", Health(True,  26.0, 0)),
    Tick("bitstream reload, link down",  Health(False,  0.0, 0)),
    Tick("link restored",                Health(True,  25.0, 0)),
]


def main() -> int:
    print(f"p99 budget {FEED.p99_budget_us:.0f} us (slide 3). FPGA path first, CPU feed handler as the fallback.\n")
    print(f"{'interval':<30} {'link':>5} {'p99 us':>8} {'dropped':>8}   path")
    current = Path.DEVICE
    switches = 0
    on_fallback = 0
    for t in DAY:
        nxt = choose(t.health, FEED)
        if nxt != current:
            switches += 1
        if nxt == Path.CPU_FALLBACK:
            on_fallback += 1
        link = "up" if t.health.link_up else "DOWN"
        mark = "   <- switch" if nxt != current else ""
        print(f"{t.what:<30} {link:>5} {t.health.p99_us:8.1f} {t.health.dropped:8d}   {nxt.value}{mark}")
        current = nxt
    print(f"\n{switches} switches, {on_fallback} of {len(DAY)} intervals on the fallback: "
          "slower, but no message was traded blind.")
    print("every branch of choose() reads a counter, so a device without counters cannot have a fallback.")
    print("run the switch in a drill: a fallback that was never exercised is only a hope.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
