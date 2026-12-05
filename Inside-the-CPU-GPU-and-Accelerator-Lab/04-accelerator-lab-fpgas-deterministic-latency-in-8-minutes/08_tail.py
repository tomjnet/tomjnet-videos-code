#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 8: deterministic latency: no tail (Python version of 08_tail.cpp)

Run: python3 08_tail.py
"""
import sys


class Mt19937:
    """std::mt19937, written out so the numbers match the C++ run exactly.

    Python's random module uses the same generator but seeds it another way
    (init_by_array), so random.seed(42) would give other draws than std::mt19937(42).
    """

    def __init__(self, seed: int) -> None:
        self.mt = [0] * 624
        self.mt[0] = seed & 0xFFFFFFFF
        for i in range(1, 624):
            prev = self.mt[i - 1]
            self.mt[i] = (1812433253 * (prev ^ (prev >> 30)) + i) & 0xFFFFFFFF
        self.index = 624

    def _twist(self) -> None:
        mt = self.mt
        for i in range(624):
            y = (mt[i] & 0x80000000) | (mt[(i + 1) % 624] & 0x7FFFFFFF)
            v = mt[(i + 397) % 624] ^ (y >> 1)
            if y & 1:
                v ^= 0x9908B0DF
            mt[i] = v
        self.index = 0

    def __call__(self) -> int:
        if self.index >= 624:
            self._twist()
        y = self.mt[self.index]
        self.index += 1
        y ^= y >> 11
        y ^= (y << 7) & 0x9D2C5680
        y ^= (y << 15) & 0xEFC60000
        y ^= y >> 18
        return y & 0xFFFFFFFF


# CPU path: a fast median plus rare stalls (cache miss, IRQ,
# context switch). FPGA path: depth times period, every time.
def cpu_ns(rng: Mt19937) -> float:
    ns = 800.0 + rng() % 200  # typical software path
    if rng() % 50 == 0:  # 2 percent: a stall
        ns += 20000.0
    return ns


def fpga_ns() -> float:
    return 4 * 4.0  # 16 ns, no tail


# Print median, p99 and max of both: only one has a tail.
def percentile(sorted_v: list[float], p: float) -> float:
    i = int(p * (len(sorted_v) - 1))  # truncates, as the C++ size_t cast does
    return sorted_v[i]


def report(name: str, v: list[float]) -> None:
    v = sorted(v)
    med = percentile(v, 0.50)
    print(f"{name:<14}{med:>10.0f}{percentile(v, 0.99):>10.0f}{percentile(v, 0.999):>10.0f}"
          f"{v[-1]:>10.0f}{v[-1] / med:>10.0f}")


def histogram(name: str, v: list[float], lo: float, hi: float, buckets: int) -> None:
    count = [0] * (buckets + 1)  # the last bucket collects everything above hi
    for ns in v:
        b = buckets if ns >= hi else int((ns - lo) / (hi - lo) * buckets)
        count[max(b, 0)] += 1
    print(f"\n{name}")
    for b in range(buckets + 1):
        start = lo + (hi - lo) * b / buckets
        n = count[b]
        stars = 0 if n == 0 else 1 + n * 50 // len(v)  # integer math, as in the C++
        label = "  above " if b == buckets else "  from  "
        print(f"{label}{start:>7.0f} ns {n:>7} " + "*" * stars)


def main() -> int:
    n = 100000
    rng = Mt19937(42)  # fixed seed: every run and every toolchain does the same work
    cpu = [cpu_ns(rng) for _ in range(n)]
    fpga = [fpga_ns() for _ in range(n)]

    print(f"a model with typical orders of magnitude, not a measurement: {n} packets per path\n")
    print("path            median       p99     p99.9       max   max/med")
    report("CPU software", cpu)
    report("FPGA pipeline", fpga)

    histogram("CPU software path: a tight body and a tail far to the right", cpu, 800.0, 1000.0, 4)
    histogram("FPGA pipeline: one bucket", fpga, 0.0, 40.0, 4)

    print("\nthe median tells you how fast the path usually is, the p99 tells you who loses the trade")
    print("a real card adds the network interface and the transceivers: tens to hundreds of ns wire to wire,")
    print("but still the same number of clocks for every packet")
    return 0


if __name__ == "__main__":
    sys.exit(main())
