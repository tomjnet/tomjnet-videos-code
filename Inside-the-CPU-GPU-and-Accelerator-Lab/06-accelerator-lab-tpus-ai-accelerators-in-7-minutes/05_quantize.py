#!/usr/bin/env python3
"""TPUs and AI Accelerators in 7 Minutes - slide 5: quantize with a scale factor (Python version of 05_quantize.cpp)

Run: python3 05_quantize.py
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


# symmetric int8: real value = scale * q, with q in -127..127
# 4 bytes become 1: a quarter of the memory traffic per weight
def scale_of(x: list[float]) -> float:
    top = 0.0
    for v in x:
        top = max(top, abs(v))
    return f32(top / 127.0)                  # largest value maps to 127


def quantize(v: float, scale: float) -> int:
    q = round_half_away(f32(v / scale))     # nearest step: the error
    return int(min(max(q, -127.0), 127.0))


BYTES_FLOAT = 4                              # sizeof(float)
BYTES_INT8 = 1                               # sizeof(std::int8_t)


# prints the round trip of every value and returns the worst error
def round_trip(x: list[float]) -> float:
    scale = scale_of(x)
    print(f"  scale = {scale:.6f}  (half a step = {f32(scale / 2.0):.6f})")
    print("      value     q   scale * q      error")
    worst = 0.0
    for v in x:
        q = quantize(v, scale)
        back = f32(scale * q)
        err = f32(abs(back - v))
        worst = max(worst, err)
        print(f"  {v:9.4f}{q:6}{back:12.4f}{err:11.4f}")
    print(f"  worst error {worst:.4f}, bytes: {len(x) * BYTES_FLOAT} as float, "
          f"{len(x) * BYTES_INT8} as int8")
    return worst


def main() -> int:
    weights = [f32(w) for w in (0.0123, -0.4410, 0.2505, 0.9800, -0.7731, 0.0042, -0.1199, 0.5555)]

    print("well behaved tensor:")
    scale = scale_of(weights)
    worst = round_trip(weights)
    if worst > f32(f32(scale / 2.0) + f32(1e-6)):
        print("the round trip lost more than half a step")
        return 1

    print("\nthe same tensor with one outlier (20.0): the scale stretches")
    weights.append(20.0)
    worst_outlier = round_trip(weights)
    print(f"\nworst error grew {f32(worst_outlier / worst):.1f} times: the small values now share a few levels")
    print("production stacks answer with one scale per channel and calibration data")
    return 0


if __name__ == "__main__":
    sys.exit(main())
