#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 7: fix the shape: sequential addressing (Python version of 07_reduce_sequential.cpp)

Run: python3 07_reduce_sequential.py

The same tree of adds with the live threads packed at the front (tid < s). A warp is now either full or
not issued at all, and neighbouring lanes read neighbouring addresses. Compare the table with the one
of 05_reduce_interleaved: same sum, same 63 adds, far fewer warp steps, idle lanes and transactions.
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

    def load(self, c: Counters, site: int, addr: int) -> int:
        joins = (c.steps == self.last_step[site]         # same warp step
                 and addr == self.last_addr[site] + 1)   # the next address
        if not joins:
            c.mem_transactions += 1                      # a new trip to VRAM
        self.last_step[site] = c.steps
        self.last_addr[site] = addr
        return self.cell[addr]

    def store(self, c: Counters, addr: int, v: int) -> None:   # same rule, site 2
        joins = c.steps == self.last_step[2] and addr == self.last_addr[2] + 1
        if not joins:
            c.mem_transactions += 1
        self.last_step[2] = c.steps
        self.last_addr[2] = addr
        self.cell[addr] = v


def snapshot(c: Counters) -> Counters:
    return Counters(c.steps, c.idle_lane_steps, c.mem_transactions, c.stalls)


def main() -> int:
    N = 64                                       # one block of 64 threads, 8 warps of 8 lanes
    x = Memory(N)
    expected = sum(x.cell)
    c = Counters()
    s = 1

    print("pass  stride  warps issued  idle lane steps  transactions")
    before = Counters()

    def print_pass(pass_no: int) -> None:
        nonlocal before
        print(f"  {pass_no}\t{s}\t{c.steps - before.steps}\t\t"
              f"{c.idle_lane_steps - before.idle_lane_steps}\t\t"
              f"{c.mem_transactions - before.mem_transactions}")
        before = snapshot(c)

    pass_no = 0

    # same sum, sequential addressing: the live threads are tid < s
    # one line changes the test, one line changes the loop
    def test(tid: int) -> bool:
        return tid < s

    def add(tid: int, k: Counters) -> None:
        # lane tid reads x[tid] and x[tid + s]: next to lane tid - 1
        x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s))

    s = N // 2
    while s > 0:                                 # same log2(N) passes
        run_block_if(test, add, N, c)            # warps past s agree
        pass_no += 1
        print_pass(pass_no)
        s //= 2
    # cost: idle lanes only in the last passes (4, 2 and 1 threads),
    # and each load instruction is one transaction per warp

    lane_steps = c.steps * WARP
    print(f"\ntotal: {c.steps} warp steps = {lane_steps} lane steps, "
          f"{c.idle_lane_steps} of them idle, {c.mem_transactions} memory transactions")
    print(f"sum = {x.cell[0]} (expected {expected})")
    return 0 if x.cell[0] == expected else 1


if __name__ == "__main__":
    sys.exit(main())
