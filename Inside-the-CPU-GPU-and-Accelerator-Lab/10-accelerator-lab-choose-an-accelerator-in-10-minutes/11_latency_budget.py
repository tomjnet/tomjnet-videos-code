#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 11: benchmark plan: measure end to end (Python version of 11_latency_budget.cpp)

Run: python3 11_latency_budget.py
"""
import random
import sys
from dataclasses import dataclass


# End to end budget: every stage counts, not only the device.
@dataclass(frozen=True)
class Stage:
    name: str
    p50_us: float
    p99_us: float


PATH: list[Stage] = [
    Stage("wire to device",   0.5,  0.6),   # typical, not measured
    Stage("decode on device", 0.8,  0.9),
    Stage("DMA to host ring", 2.0,  4.0),   # one PCIe crossing
    Stage("strategy thread",  6.0, 25.0),   # the host owns the tail
    Stage("order to wire",    3.0,  9.0),
]

BUDGET_US = 50.0      # the p99 budget of slide 3, wire to order
MESSAGES = 200_000    # one replayed burst, the same size as the C++ run (about a second in Python)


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


def draw(s: Stage, rng: random.Random) -> float:
    """A model of one stage: 98 of 100 messages land near the median, 2 of 100 land around the p99,
    so the 99th percentile of the stage is its p99_us.

    Fixed seed and plain arithmetic on the raw generator, so every toolchain replays the same burst.
    """
    u = rng.getrandbits(32) / 4294967296.0   # [0, 1)
    v = rng.getrandbits(32) / 4294967296.0
    if u < 0.98:
        return s.p50_us * (0.9 + 0.2 * v)    # the body: median plus or minus 10 percent
    return s.p99_us * (0.75 + 0.5 * v)       # the tail: 0.75 to 1.25 times the p99


def percentile(v: list[float], p: float) -> float:
    v.sort()
    i = int(p * (len(v) - 1))
    return v[i]


def main() -> int:
    # 1. The budget on paper: add the stages.
    print(f"{'stage (typical)':<18} {'p50 us':>9} {'p99 us':>9} {'share of p99':>12}")
    sum50 = 0.0
    sum99 = 0.0
    for s in PATH:
        sum50 += s.p50_us
        sum99 += s.p99_us
    for s in PATH:
        print(f"{s.name:<18} {s.p50_us:9.1f} {s.p99_us:9.1f} {100.0 * s.p99_us / sum99:11.0f}%")
    print(f"{'sum':<18} {sum50:9.1f} {sum99:9.1f}   budget {BUDGET_US:.0f} us")
    device_share = 100.0 * (PATH[0].p99_us + PATH[1].p99_us) / sum99
    print(f"the two device stages are {device_share:.0f}% of the summed p99: "
          "a device only benchmark misses the rest.")

    # 2. Percentiles do not add. Replay a burst through the model and read the real end to end p99.
    rng = mt19937(20260917)
    total = [0.0] * MESSAGES
    per_stage: list[list[float]] = []
    for s in PATH:
        times = [draw(s, rng) for _ in range(MESSAGES)]   # same draw order as the C++: stage by stage
        per_stage.append(times)
        for m, t in enumerate(times):
            total[m] += t                                  # stages are independent in this model
    model_sum99 = 0.0
    for times in per_stage:
        model_sum99 += percentile(times, 0.99)
    ordered = list(total)
    e2e50 = percentile(ordered, 0.50)
    e2e99 = percentile(ordered, 0.99)
    e2e999 = percentile(ordered, 0.999)

    print(f"\nmodel replay of {MESSAGES} messages (a simulation, not a measurement)")
    print(f"  sum of the per stage p99   {model_sum99:7.1f} us   a pessimistic bound")
    print(f"  end to end median          {e2e50:7.1f} us")
    print(f"  end to end p99             {e2e99:7.1f} us   the number the plan reports")
    print(f"  end to end p99.9           {e2e999:7.1f} us   the deep tail of the burst")
    p99_verdict = "inside" if e2e99 <= BUDGET_US else "OUTSIDE"
    p999_verdict = "inside" if e2e999 <= BUDGET_US else "OUTSIDE"
    print(f"  budget                     {BUDGET_US:7.1f} us   p99 {p99_verdict}, p99.9 {p999_verdict}")
    print("all stages rarely hit their tail on the same message, so the real p99 sits under the sum:")
    print("timestamp every message at the wire and at the order, and take the percentile of the difference.")

    # 3. The plan itself.
    print("\nbenchmark plan")
    print("  1. measure wire to order with hardware timestamps, plus t0 to t3 per stage")
    print("  2. replay a recorded burst at the peak rate, not a steady load")
    print("  3. report median, p99 and p99.9, never the mean")
    print("  4. run the same harness on the runner up: that is the baseline")
    print("  5. take the timings on real Linux hardware, not in a virtual machine")
    return 0


if __name__ == "__main__":
    sys.exit(main())
