#!/usr/bin/env python3
"""Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 7: aos against soa, counted (Python version of 07_aos_vs_soa.cpp)

Run: python3 07_aos_vs_soa.py

The same kernel reads x, y and z of particle tid from two layouts. Lockstep issues the load of one field
to all 8 lanes at once, so what matters is the distance between the same field of neighbouring particles.
"""
import ctypes                                    # sizeof and offsetof of the C++ struct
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


X, Y, Z, M = 0, 128, 256, 384                    # SoA: base address of each array of 32 floats


class Particle(ctypes.Structure):                # AoS: 16 bytes each, laid out like the C++ struct
    _fields_ = [("x", ctypes.c_float), ("y", ctypes.c_float), ("z", ctypes.c_float), ("mass", ctypes.c_float)]


def main() -> int:
    bus = Bus()
    c = Counters()

    def aos(tid: int, c: Counters) -> None:      # a field: 16 bytes apart
        load(bus, tid, 16 * tid + 0, 4)          # p[tid].x
        load(bus, tid, 16 * tid + 4, 4)          # p[tid].y
        load(bus, tid, 16 * tid + 8, 4)          # p[tid].z

    def soa(tid: int, c: Counters) -> None:      # SoA: three float arrays
        load(bus, tid, X + 4 * tid, 4)           # x[tid]
        load(bus, tid, Y + 4 * tid, 4)           # y[tid]
        load(bus, tid, Z + 4 * tid, 4)           # z[tid]
    # 32 threads, 96 loads each: AoS 96 transactions, SoA 12

    if ctypes.sizeof(Particle) != 16:            # the static_assert of the C++, checked at run time
        print("error: the model addresses assume four floats of 4 bytes")
        return 1
    print(f"sizeof(Particle) = {ctypes.sizeof(Particle)}, offsetof y = {Particle.y.offset}, "
          f"offsetof z = {Particle.z.offset}")
    print("32 threads read x, y and z: 3 load instructions per thread")
    run_coalesced(aos, 32, bus, c)
    t_aos = take(bus, c, "AoS p[tid].x .y .z")
    run_coalesced(soa, 32, bus, c)
    t_soa = take(bus, c, "SoA x[tid] y[tid] z[tid]")
    print(f"the same 384 bytes: {t_aos // t_soa} times the trips, about {(t_aos - t_soa) * 100}"
          " ns more waiting at a typical 100 ns per trip\n")

    print("fields read per thread: AoS never coalesces, even when the kernel reads the whole struct")
    soa_base = [X, Y, Z, M]
    ok = True
    for fields in range(1, 5):
        def aos_n(tid: int, c: Counters, fields: int = fields) -> None:
            for f in range(fields):
                load(bus, tid, 16 * tid + 4 * f, 4)

        def soa_n(tid: int, c: Counters, fields: int = fields) -> None:
            for f in range(fields):
                load(bus, tid, soa_base[f] + 4 * tid, 4)

        run_coalesced(aos_n, 32, bus, c)
        n = f"{fields} field" if fields == 1 else f"{fields} fields"
        a = take(bus, c, f"AoS, {n}")
        run_coalesced(soa_n, 32, bus, c)
        s = take(bus, c, f"SoA, {n}")
        ok = ok and a == 32 * fields and s == 4 * fields
    print("a single thread that reads its whole struct is contiguous; a warp is not a single thread")

    ok = ok and t_aos == 96 and t_soa == 12
    if not ok:
        print("error: the counters differ from the slide")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
