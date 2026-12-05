#!/usr/bin/env python3
"""Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 6: contiguous, strided, scattered (Python version of 06_patterns.cpp)

Run: python3 06_patterns.py

Three kernels with one load per thread, 32 threads, 4 warps of 8 lanes. Only the way tid becomes an
address differs, and that alone decides the number of memory transactions.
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


WIDTH = 32                                       # a row of the 2D array: a[tid * WIDTH] walks down a column


def main() -> int:
    index = [(i * 13) % 32 for i in range(32)]   # a fixed shuffle: the same gather on every run
    c = Counters()

    bus = Bus()             # float a[]: element i sits at address 4 * i

    def contiguous(tid: int, c: Counters) -> None:
        load(bus, tid, 4 * tid, 4)             # a[tid]

    def strided(tid: int, c: Counters) -> None:
        load(bus, tid, 4 * (tid * WIDTH), 4)   # a[tid * WIDTH], a column

    def scattered(tid: int, c: Counters) -> None:
        load(bus, tid, 4 * index[tid], 4)      # a[index[tid]], a gather

    print(f"32 threads, one float per thread, {WARP} lanes per warp")
    run_coalesced(contiguous, 32, bus, c)  # 32 loads,  4 transactions
    t_contiguous = take(bus, c, "a[tid]")
    run_coalesced(strided, 32, bus, c)     # 32 loads, 32; scattered too
    t_strided = take(bus, c, "a[tid * WIDTH]")
    run_coalesced(scattered, 32, bus, c)
    t_scattered = take(bus, c, "a[index[tid]]")
    print(f"the same 128 bytes every time: {t_strided // t_contiguous} times the trips\n")

    print("stride sweep, a[tid * s]: any hole between two lanes breaks the run")
    ok = True
    for s in (1, 2, 4, 16):
        def kernel(tid: int, c: Counters, s: int = s) -> None:
            load(bus, tid, 4 * (tid * s), 4)
        run_coalesced(kernel, 32, bus, c)
        trips = take(bus, c, f"s = {s}")
        ok = ok and trips == (4 if s == 1 else 32)

    print("\nthe gather again, after sorting the index table")
    index.sort()                                 # the 32 picks are dense, so sorted they are 0, 1, 2 and so on
    run_coalesced(scattered, 32, bus, c)
    t_sorted = take(bus, c, "a[index[tid]], sorted")
    print("sorting helps only because these picks are dense: sparse picks stay apart when sorted")

    ok = ok and t_contiguous == 4 and t_strided == 32 and t_scattered == 32 and t_sorted == 4
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
