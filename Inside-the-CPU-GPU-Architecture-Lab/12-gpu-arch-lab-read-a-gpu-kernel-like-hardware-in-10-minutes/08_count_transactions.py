#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 8: question 3: memory traffic and coalescing (Python version of 08_count_transactions.cpp)

Run: python3 08_count_transactions.py

The memory model on its own. A warp of eight lanes issues one load instruction; the model counts how
many transactions that costs for three address patterns: neighbours (stride 1), strided (stride 2) and
scattered. Then the two reductions of this episode are counted with it.
"""
import sys
from collections.abc import Callable
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


@dataclass
class Counters:                                  # what the hardware would pay; kernels and helpers bump them
    steps: int = 0                               # instructions issued to the warp (one per lockstep step)
    idle_lane_steps: int = 0                     # lane was masked off while the warp ran a step
    mem_transactions: int = 0                    # trips to global memory
    stalls: int = 0                              # steps a warp waited on memory
    # Python ints never wrap, so every count matches the std::uint64_t counters of the C++ run


@dataclass
class Lane:                                      # one SIMT thread of the warp
    tid: int = 0
    active: bool = True


Mask = list[bool]                                # which lanes take the current step, WARP entries
Kernel = Callable[[int, Counters], None]         # kernel(tid, c)


def run_warp(kernel: Kernel, first_tid: int, n_threads: int, c: Counters) -> None:
    for lane in range(WARP):                     # lockstep: same kernel, tid differs per lane
        tid = first_tid + lane
        if tid < n_threads:
            kernel(tid, c)                       # padded lanes past n_threads do nothing
        else:
            c.idle_lane_steps += 1
    c.steps += 1


def run_block(kernel: Kernel, n_threads: int, c: Counters) -> None:
    for first in range(0, n_threads, WARP):      # a block of threads is cut into warps
        run_warp(kernel, first, n_threads, c)


# ---- helper of this episode, built on run_warp: the test is the active mask of each warp ----
Test = Callable[[int], bool]                     # test(tid)


def run_block_if(test: Test, body: Kernel, n_threads: int, c: Counters) -> None:
    for first in range(0, n_threads, WARP):
        m: Mask = [first + lane < n_threads and test(first + lane) for lane in range(WARP)]
        if not any(m):
            continue                             # every lane agrees to skip: the warp is not issued

        def masked(tid: int, k: Counters) -> None:
            if m[tid - first]:
                body(tid, k)
            else:
                k.idle_lane_steps += 1           # masked off, but the warp still ran the step

        run_warp(masked, first, n_threads, c)


# ---- global memory model of this episode: counts transactions, not loads ----
NO_STEP = 2**64 - 1                              # std::numeric_limits<std::uint64_t>::max(): no step yet


class Memory:
    def __init__(self, n: int) -> None:
        self.cell: list[int] = [(i * 7) % 10 + 1 for i in range(n)]
        self.last_step: list[int] = [NO_STEP] * 3    # per site: 0 and 1 are the two loads, 2 is the store
        self.last_addr: list[int] = [-2] * 3

    # the memory model: one transaction per run of neighbouring
    # addresses issued by the same load instruction in the same step
    def load(self, c: Counters, site: int, addr: int) -> int:
        joins = (c.steps == self.last_step[site]         # same warp step
                 and addr == self.last_addr[site] + 1)   # the next address
        if not joins:
            c.mem_transactions += 1                      # a new trip to VRAM
        self.last_step[site] = c.steps
        self.last_addr[site] = addr
        return self.cell[addr]
    # interleaved: stride 2s, never joins. sequential: stride 1, joins

    def store(self, c: Counters, addr: int, v: int) -> None:   # same rule, site 2
        joins = c.steps == self.last_step[2] and addr == self.last_addr[2] + 1
        if not joins:
            c.mem_transactions += 1
        self.last_step[2] = c.steps
        self.last_addr[2] = addr
        self.cell[addr] = v


def one_warp(name: str, addr: list[int]) -> int:
    x = Memory(64)
    c = Counters()
    total = 0

    def kernel(tid: int, k: Counters) -> None:
        nonlocal total
        total += x.load(k, 0, addr[tid])

    run_warp(kernel, 0, WARP, c)
    print(f"  {name}: {c.mem_transactions} transaction(s) for 8 loads (checksum {total})")
    return c.mem_transactions


def reduce_counted(version: int, n: int) -> int:
    """Version 0 is interleaved, version 1 sequential; returns the memory transactions."""
    x = Memory(n)
    c = Counters()
    s = 1

    def add(tid: int, k: Counters) -> None:
        x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s))

    def interleaved(tid: int) -> bool:
        return tid % (2 * s) == 0

    def sequential(tid: int) -> bool:
        return tid < s

    if version == 0:
        while s < n:
            run_block_if(interleaved, add, n, c)
            s *= 2
    else:
        s = n // 2
        while s > 0:
            run_block_if(sequential, add, n, c)
            s //= 2
    return c.mem_transactions


def main() -> int:
    print("one load instruction, one warp of 8 lanes:")
    contiguous = one_warp("neighbours 0,1,2,3,4,5,6,7  ", [0, 1, 2, 3, 4, 5, 6, 7])
    strided = one_warp("strided    0,2,4,6,8,10,12,14", [0, 2, 4, 6, 8, 10, 12, 14])
    scattered = one_warp("scattered  5,40,2,63,17,9,30,1", [5, 40, 2, 63, 17, 9, 30, 1])

    N = 64
    print("\nthe two reductions, 64 threads:")
    result = [0, 0]
    for version in range(2):
        result[version] = reduce_counted(version, N)
        name = "interleaved" if version == 0 else "sequential "
        print(f"  {name}: {result[version]} transactions for 126 loads and 63 stores")
    print("\nsame data, same adds: only the addresses of neighbouring lanes changed")

    ok = contiguous == 1 and strided == 8 and scattered == 8 and result[0] == 189 and result[1] == 30
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
