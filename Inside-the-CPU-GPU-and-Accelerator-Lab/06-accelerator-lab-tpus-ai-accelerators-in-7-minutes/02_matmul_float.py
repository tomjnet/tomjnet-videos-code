#!/usr/bin/env python3
"""TPUs and AI Accelerators in 7 Minutes - slide 2: tensor workloads are matrix multiplies (Python version of 02_matmul_float.cpp)

Run: python3 02_matmul_float.py
"""
import statistics
import sys
import time

_sink = 0


def sink(x: int) -> None:
    """Keeps a result alive, the twin of sink() in the Low Latency C++ Lab harness."""
    global _sink
    _sink = (_sink + x) & 0xFFFFFFFFFFFFFFFF


def bench_ns(f, warmup: int = 3, repeats: int = 21) -> tuple[float, float]:
    """Warm up, repeat, keep the minimum and the median in nanoseconds."""
    for _ in range(warmup):
        f()
    samples = []
    for _ in range(repeats):
        t0 = time.perf_counter_ns()
        f()
        samples.append(time.perf_counter_ns() - t0)
    return float(min(samples)), float(statistics.median_low(samples))


class MT19937:
    """The 32 bit Mersenne Twister with the seeding of std::mt19937.

    Python's random module uses the same generator but seeds it differently,
    so this small twin gives the same numbers as the C++ run.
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
        return y


# C = A * B, all n x n, row major: the hot loop of a dense layer
# n*n*n multiply and accumulate (MAC) steps, no branches
# Python floats are doubles, the C++ uses float: the lesson here is the loop and its time.
def matmul(a: list[float], b: list[float], c: list[float], n: int) -> None:
    for i in range(n):
        for j in range(n):
            acc = 0.0                             # one output cell
            for k in range(n):
                acc += a[i * n + k] * b[k * n + j]  # one MAC step
            c[i * n + j] = acc


# the same bits on every toolchain: a float in [-1, 1) straight from the generator
def next_unit(rng: MT19937) -> float:
    return (rng() >> 8) * (2.0 / 16777216.0) - 1.0


def main() -> int:
    # a 2 x 2 product first, so the loop can be checked on paper
    a2 = [1.0, 2.0, 3.0, 4.0]
    b2 = [5.0, 6.0, 7.0, 8.0]
    c2 = [0.0] * 4
    matmul(a2, b2, c2, 2)
    print(f"2 x 2 check: [{c2[0]:g} {c2[1]:g}; {c2[2]:g} {c2[3]:g}]  expected [19 22; 43 50]")
    if c2 != [19.0, 22.0, 43.0, 50.0]:
        print("matmul is wrong")
        return 1

    print("\nMAC steps of one n x n product (n*n*n):")
    for n in (64, 256, 1024, 4096):
        steps = n * n * n                        # integers: the same counts as the C++ run
        kib = 3 * n * n * 4 // 1024
        print(f"  n = {n:4}  {steps:12} steps, {kib:7} KiB in three float matrices")

    # The C++ times n = 256 (16.7 million MAC steps). Pure Python is roughly
    # a hundred times slower per step, so this twin times n = 64 to finish in seconds.
    n = 64
    cells = n * n
    rng = MT19937(42)
    a = [0.0] * cells
    b = [0.0] * cells
    c = [0.0] * cells
    for i in range(cells):
        a[i] = next_unit(rng)
        b[i] = next_unit(rng)

    def run() -> None:
        matmul(a, b, c, n)
        sink(int(c[cells // 2] * 1000.0 + 100000.0))

    min_ns, median_ns = bench_ns(run, warmup=1, repeats=5)
    macs = n * n * n
    # Python is much slower than C++: compare these numbers with each other, not with the C++ run.
    print(f"\nnaive float matmul, n = {n}, this machine (Python):")
    print(f"  min {min_ns / 1e6:.2f} ms, median {median_ns / 1e6:.2f} ms")
    print(f"  about {min_ns / macs:.2f} ns per MAC step on one core")
    print("one step, repeated n*n*n times, no branches: the best case for special hardware")
    return 0


if __name__ == "__main__":
    sys.exit(main())
