#!/usr/bin/env python3
"""Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 8: alignment is a separate condition (Python version of 08_alignment.cpp)

Run: python3 08_alignment.py

The same stride 1 kernel, run with different base addresses. Coalescing is about the distance between
lanes; alignment is about where the run starts, because a transaction never crosses a 64 byte boundary.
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


def main() -> int:
    bus = Bus()
    c = Counters()

    # the same contiguous kernel: only the base address of a[] moves
    def at(base: int) -> Kernel:
        def kernel(tid: int, c: Counters) -> None:
            load(bus, tid, base + 4 * tid, 4)    # a[tid], stride 1
        return kernel

    print("32 threads read a[tid], stride 1; only the base address of a[] changes")
    run_coalesced(at(0), 32, bus, c)   # base on a 64 line: 4 transactions
    t_aligned = take(bus, c, "base 0")
    run_coalesced(at(4), 32, bus, c)   # 4 bytes off:       6 transactions
    t_off = take(bus, c, "base 4")
    # a run that crosses a 64 byte boundary is cut in two

    print("\nbase sweep: a warp covers 32 bytes, so it fits a burst only from base 0 or base 32")
    ok = True
    for base in range(0, 64, 8):
        run_coalesced(at(base), 32, bus, c)
        trips = take(bus, c, f"base {base}")
        ok = ok and trips == (4 if base % 32 == 0 else 6)

    header = 20                                  # a 20 byte header in front of the data: the usual culprit
    padded = (header + BURST - 1) // BURST * BURST   # integer rounding up, as in the C++
    print(f"\na {header} byte header in front of the data, then the same header padded to {padded}")
    run_coalesced(at(header), 32, bus, c)
    t_header = take(bus, c, "base 20")
    run_coalesced(at(padded), 32, bus, c)
    t_padded = take(bus, c, "base 64")
    print("perfect stride in every row: alignment is a second, separate condition")

    ok = ok and t_aligned == 4 and t_off == 6 and t_header == 6 and t_padded == 4
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
