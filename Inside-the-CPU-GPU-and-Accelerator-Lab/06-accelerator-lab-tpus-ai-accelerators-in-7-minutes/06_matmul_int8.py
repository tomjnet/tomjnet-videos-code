#!/usr/bin/env python3
"""TPUs and AI Accelerators in 7 Minutes - slide 6: int8 matrix multiply and the error (Python version of 06_matmul_int8.cpp)

Run: python3 06_matmul_int8.py
"""
import math
import struct
import sys

_F32 = struct.Struct("f")


def f32(x: float) -> float:
    """Rounds a Python float (a double) to the nearest C++ float.

    Every float step of the C++ goes through here, so each printed digit
    matches the C++ run exactly.
    """
    return _F32.unpack(_F32.pack(x))[0]


def round_half_away(x: float) -> float:
    """std::round: halves go away from zero (Python's round() goes to even)."""
    return math.copysign(math.floor(abs(x) + 0.5), x)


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


# slide 2: the float reference (float32 rounding after every multiply and add, as in C++)
def matmul(a: list[float], b: list[float], c: list[float], n: int) -> None:
    for i in range(n):
        for j in range(n):
            acc = 0.0
            for k in range(n):
                acc = f32(acc + f32(a[i * n + k] * b[k * n + j]))
            c[i * n + j] = acc


# slide 5: symmetric int8 with one scale per tensor
def scale_of(x: list[float]) -> float:
    top = 0.0
    for v in x:
        top = max(top, abs(v))
    return f32(top / 127.0)


def quantize(v: float, scale: float) -> int:
    q = round_half_away(f32(v / scale))
    return int(min(max(q, -127.0), 127.0))


# int8 inputs, int32 accumulator: 127 * 127 * n must not overflow
# integer MAC steps, one rescale per output cell: scale_a * scale_b
def matmul_i8(a: list[int], b: list[int], c: list[float],
              n: int, scale_a: float, scale_b: float) -> None:
    for i in range(n):
        for j in range(n):
            acc = 0                               # as a MAC cell does: exact integer sum
            for k in range(n):
                acc += a[i * n + k] * b[k * n + j]
            c[i * n + j] = f32(f32(acc * scale_a) * scale_b)


# the same bits on every toolchain: a float in [-1, 1) straight from the generator
def next_unit(rng: MT19937) -> float:
    return f32((rng() >> 8) * (2.0 / 16777216.0) - 1.0)


BYTES_FLOAT = 4                              # sizeof(float)
BYTES_INT8 = 1                               # sizeof(std::int8_t)


# quantizes both inputs, multiplies both ways, prints the error; returns the relative error
def compare(a: list[float], b: list[float], n: int) -> float:
    cells = len(a)
    scale_a = scale_of(a)
    scale_b = scale_of(b)
    qa = [quantize(v, scale_a) for v in a]
    qb = [quantize(v, scale_b) for v in b]

    ref = [0.0] * cells
    got = [0.0] * cells
    matmul(a, b, ref, n)
    matmul_i8(qa, qb, got, n, scale_a, scale_b)

    max_err = 0.0
    sum_err = 0.0
    max_out = 0.0
    for i in range(cells):                    # double math from here on, as in C++
        err = abs(got[i] - ref[i])
        max_err = max(max_err, err)
        sum_err += err
        max_out = max(max_out, abs(ref[i]))
    print(f"  scale_a {scale_a:.6f}, scale_b {scale_b:.6f}")
    print(f"  first cell: float {ref[0]:.4f}, int8 {got[0]:.4f}")
    print(f"  largest output {max_out:.4f}, max error {max_err:.4f}, mean error {sum_err / cells:.4f}")
    print(f"  max error relative to the largest output: {100.0 * max_err / max_out:.2f} percent")
    return max_err / max_out


def main() -> int:
    n = 64
    cells = n * n
    print(f"accumulator headroom: 127 * 127 * {n} = {127 * 127 * n}, int32 holds 2147483647\n")

    rng = MT19937(42)
    a = [0.0] * cells
    b = [0.0] * cells
    for i in range(cells):
        a[i] = next_unit(rng)
        b[i] = next_unit(rng)

    print(f"values in [-1, 1), n = {n}:")
    clean = compare(a, b, n)
    if clean > 0.05:
        print("the int8 product is further from float than quantization explains")
        return 1

    print("\nthe same inputs with one outlier (a[0] = 40.0):")
    a[0] = 40.0
    outlier = compare(a, b, n)
    print(f"\nrelative error grew {outlier / clean:.1f} times: one value stretched scale_a for the whole tensor")
    print(f"bytes per matrix: {cells * BYTES_FLOAT} as float, {cells * BYTES_INT8} as int8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
