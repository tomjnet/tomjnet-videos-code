#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 3: a lut is a truth table (Python version of 03_lut.cpp)

Run: python3 03_lut.py
"""
import sys
from dataclasses import dataclass


@dataclass
class Lut4:
    """A 4 input LUT is 16 bits of configuration: a truth table."""

    table: int  # loaded from the bitstream, 16 bits

    def eval(self, a: int, b: int, c: int, d: int) -> int:
        index = a | (b << 1) | (c << 2) | (d << 3)
        return (self.table >> index) & 1  # a lookup, no opcode


def bits(i: int) -> tuple[int, int, int, int]:
    """The inputs a, b, c, d of table index i."""
    return i & 1, (i >> 1) & 1, (i >> 2) & 1, (i >> 3) & 1


def print_truth_table(name: str, lut: Lut4) -> None:
    print(f"{name} (table = 0x{lut.table:x})")
    print("  d c b a | out")
    for i in range(16):
        a, b, c, d = bits(i)
        print(f"  {d} {c} {b} {a} |  {lut.eval(a, b, c, d)}")


def main() -> int:
    and4 = Lut4(0x8000)  # only index 15 is 1: a AND b AND c AND d
    xor4 = Lut4(0x6996)  # parity of the four inputs
    # Same silicon, 16 other bits, another gate: "reconfigurable".

    print_truth_table("and4", and4)
    print_truth_table("xor4", xor4)

    # Check the two tables against the gates they claim to be: every one of the 16 input patterns.
    wrong = 0
    for i in range(16):
        a, b, c, d = bits(i)
        want_and = a & b & c & d
        want_xor = (a ^ b ^ c ^ d) & 1
        if and4.eval(a, b, c, d) != want_and:
            wrong += 1
        if xor4.eval(a, b, c, d) != want_xor:
            wrong += 1
    print(f"\nmismatches against a & b & c & d and a ^ b ^ c ^ d: {wrong}")

    # "Reconfigure": build the table of any 4 input function by evaluating it once per index.
    # This is what synthesis does for every LUT of a design; the bitstream carries the results.
    majority = Lut4(0)
    for i in range(16):
        if sum(bits(i)) >= 3:
            majority.table = (majority.table | (1 << i)) & 0xFFFF
    print(f"majority of 4 (3 or more ones) needs table = 0x{majority.table:x}")
    print(f"majority.eval(1, 1, 1, 0) = {majority.eval(1, 1, 1, 0)}"
          f", majority.eval(1, 0, 1, 0) = {majority.eval(1, 0, 1, 0)}")
    print("a real 6 input LUT holds 64 bits; a mid range part has hundreds of thousands of them")
    return 0 if wrong == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
