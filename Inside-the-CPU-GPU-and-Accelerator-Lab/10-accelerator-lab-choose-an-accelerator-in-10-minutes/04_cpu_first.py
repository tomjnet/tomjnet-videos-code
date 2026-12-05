#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 4: when the cpu is the right answer (Python version of 04_cpu_first.cpp)

Run: python3 04_cpu_first.py
"""
import sys
from dataclasses import dataclass


def cpu_is_enough(cpu_us: float, dev_us: float, trip_us: float, budget_us: float) -> bool:
    """Offload pays only when the saved compute beats the round trip.

    Small message, tight budget: the CPU often wins by default.
    """
    if cpu_us <= budget_us and cpu_us <= dev_us + trip_us:
        return True    # no PCIe crossing, no second toolchain
    return False       # now the scorecard is worth the effort


# Typical orders of magnitude, not measurements. trip_us is what the data pays to reach the device
# and come back: a lookaside device (GPU) pays PCIe twice plus a kernel launch, an inline device
# (FPGA, SmartNIC) sits on the wire where the data already passes, so its trip is about zero.
@dataclass(frozen=True)
class Case:
    what: str
    cpu_us: float
    dev_us: float
    trip_us: float
    budget_us: float


CASES: list[Case] = [
    Case("feed message decode, median, GPU lookaside",        2.0,     0.2,     40.0,      50.0),
    Case("4 KB JSON parse, branchy, GPU lookaside",          15.0,     5.0,     60.0,    1000.0),
    Case("feed decode, p99 under a burst, FPGA inline",      60.0,     1.0,      0.0,      50.0),
    Case("packet filter at line rate, SmartNIC inline",       1.5,     0.3,      0.0,       1.0),
    Case("1 GB matrix multiply, GPU lookaside",         2000000.0, 20000.0, 200000.0, 1000000.0),
]


def main() -> int:
    print(f"{'case (typical us, not measured)':<46} {'cpu':>10} {'device':>10} {'trip':>10} "
          f"{'budget':>10}  verdict")
    cpu_wins = 0
    for c in CASES:
        enough = cpu_is_enough(c.cpu_us, c.dev_us, c.trip_us, c.budget_us)
        verdict = "stay on the CPU" if enough else "open the scorecard"
        print(f"{c.what:<46} {c.cpu_us:10.1f} {c.dev_us:10.1f} {c.trip_us:10.1f} {c.budget_us:10.1f}  {verdict}")
        if enough:
            cpu_wins += 1
    print(f"\n{cpu_wins} of {len(CASES)} cases stay on the CPU: "
          "small data and branchy code lose more on the trip than they save.")
    print("the feed handler leaves the CPU for its tail, not its median: 2 us is fine, 60 us at p99 is not,")
    print("and an inline device pays no round trip, so the usual argument against offload does not apply.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
