#!/usr/bin/env python3
"""Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 5: the model: coalesce(step) (Python version of 05_coalescer.cpp)

Run: python3 05_coalescer.py

The function of the slide turns the loads of one lockstep instruction into memory transactions. A load
joins the current trip when it starts where the previous lane ended and the 64 byte burst is not full.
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


from dataclasses import field                    # import of the Bus struct, kept below the pasted simulator

# the coalescer of slide 5
BURST = 64                             # most bytes in one transaction


@dataclass
class Load:
    addr: int
    bytes: int


# the loads one instruction issued, in lane order, become trips
def coalesce(step: list[Load]) -> int:
    trips = end = limit = 0
    for ld in step:
        joins = trips > 0 and ld.addr == end and end < limit
        if not joins:
            trips += 1
            limit = (ld.addr // BURST + 1) * BURST   # integer math, as in the C++
        end = ld.addr + ld.bytes       # the next lane must start here
    return trips                       # 8 lanes: 1 at best, 8 at worst


@dataclass
class Bus:                                       # what one warp asked of memory, grouped by instruction
    steps: list[list[Load]] = field(default_factory=list)   # steps[k]: the k-th load of every lane, in lane order
    cur_tid: int = -1                            # the lane that is issuing loads right now
    k: int = 0                                   # which load instruction of the kernel comes next
    loads: int = 0                               # every load, coalesced or not


def load(b: Bus, tid: int, addr: int, nbytes: int) -> None:
    if tid != b.cur_tid:                         # a new lane starts again at its first load
        b.cur_tid = tid
        b.k = 0
    if b.k == len(b.steps):
        b.steps.append([])
    b.steps[b.k].append(Load(addr, nbytes))
    b.k += 1
    b.loads += 1


def run_coalesced(kernel: Kernel, n_threads: int, bus: Bus, c: Counters) -> None:
    for first in range(0, n_threads, WARP):      # run_block of the simulator, plus the coalescer after every warp
        run_warp(kernel, first, n_threads, c)
        for step in bus.steps:
            c.mem_transactions += coalesce(step)
        bus.steps.clear()                        # the next warp issues its own instructions
        bus.cur_tid = -1


def take(bus: Bus, c: Counters, name: str) -> int:    # print one run, then reset the counters
    trips = c.mem_transactions
    print(f"  {name:<26}{bus.loads:>4} loads{trips:>5} transactions")
    bus.loads = 0
    c.steps = c.idle_lane_steps = c.mem_transactions = c.stalls = 0   # c = Counters{} of the C++, in place
    return trips


def lanes(base: int, stride: int, nbytes: int) -> list[Load]:
    return [Load(base + stride * lane, nbytes) for lane in range(WARP)]   # one instruction: lane i loads base + stride * i


@dataclass
class Case:
    name: str
    step: list[Load]
    expect: int


def main() -> int:
    gap = lanes(0, 4, 4)
    gap[4].addr += 4                             # lanes 4 to 7 moved one float up: one hole in the run
    for i in range(5, len(gap)):
        gap[i].addr += 4
    cases = [
        Case("8 floats, stride 4, base 0", lanes(0, 4, 4), 1),
        Case("8 floats with one hole", gap, 2),
        Case("8 floats, stride 16", lanes(0, 16, 4), 8),
        Case("8 floats, stride 4, base 48", lanes(48, 4, 4), 2),
        Case("8 doubles, stride 8, base 0", lanes(0, 8, 8), 1),
        Case("8 blocks of 16 bytes", lanes(0, 16, 16), 2),
    ]

    ok = True
    print(f"coalesce(step): one instruction, {WARP} lanes, BURST = {BURST} bytes")
    for k in cases:
        trips = coalesce(k.step)
        unit = " trip" if trips == 1 else " trips"
        print(f"  {k.name:<30}{trips:>3}{unit}")
        ok = ok and trips == k.expect
    print("a hole opens a new trip; so does a 64 byte boundary; touching lanes share one\n")

    bus = Bus()                                  # the same function behind the simulator from episode 2
    c = Counters()

    def kernel(tid: int, c: Counters) -> None:
        load(bus, tid, 4 * tid, 4)               # first load instruction: a[tid]
        load(bus, tid, 4096 + 8 * tid, 4)        # second load instruction: b[2 * tid]

    print("run_coalesced(kernel, 32, bus, c): 4 warps, two load instructions per thread")
    run_coalesced(kernel, 32, bus, c)
    steps = c.steps
    trips = take(bus, c, "a[tid] and b[2 * tid]")
    print(f"  {steps} warps: a[tid] costs 1 trip per warp, b[2 * tid] costs 8, so 4 * (1 + 8) = 36")
    print(f"at a typical 100 ns per trip that is about {trips * 100} ns of waiting in this model")

    ok = ok and trips == 36 and steps == 4
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
