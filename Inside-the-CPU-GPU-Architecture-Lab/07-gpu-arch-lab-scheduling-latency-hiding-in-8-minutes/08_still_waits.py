#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 8: each warp still waits as long (Python version of 08_still_waits.cpp)

Run: python3 08_still_waits.py

The slide runs the scoreboard with one warp and with four and prints what a single warp sees: its stall
ticks and its finish tick are the same in both runs. The latency is hidden, not reduced. A third run with
eight resident warps shows the other side: past the break even the late warps queue for the SM.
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


from dataclasses import field                    # import of the Report struct, kept below the pasted simulator

# ---- the model of slide 5 ----
COMPUTE = 2    # steps between two loads
MEM_WAIT = 6   # ticks one load to VRAM takes


@dataclass
class Warp:
    first_tid: int = 0       # its lanes: first_tid .. first_tid + 7
    bursts: int = 50         # compute then load, fifty times
    run: int = COMPUTE       # steps left before the next load
    wait: int = 0            # ticks until the load returns
    done_tick: int = 0       # when its last load came back


def eligible(w: Warp) -> bool:
    return w.bursts > 0 and w.wait == 0


# ---- what the slide assumes: tick() of slide 6 and run_board() of slide 7 ----
N_THREADS = 8 * WARP                             # room for eight resident warps: no padded lanes in this episode
g_work = [0] * N_THREADS                         # steps each thread really ran


def kernel(tid: int, c: Counters) -> None:
    g_work[tid] += 1


def start_load(w: Warp, c: Counters) -> None:    # the load leaves for VRAM: the warp is stalled from now on
    w.run = COMPUTE
    w.wait = MEM_WAIT
    c.mem_transactions += 1


def land(w: Warp, now: int) -> None:             # the load is one tick closer; after the last one the warp is done
    w.wait -= 1
    if w.wait == 0:                              # bursts only counts down when the load is back, as && does in C++
        w.bursts -= 1
        if w.bursts == 0:
            w.done_tick = now


# One tick of the SM: one eligible warp gets a step, loads count down.
def tick(board: list[Warp], now: int, c: Counters) -> bool:
    pick: Warp | None = None
    for w in board:                              # the scoreboard scan
        if pick is None and eligible(w):         # first eligible wins
            pick = w
        elif w.wait > 0:
            c.stalls += 1
            land(w, now)
    if pick is None:                             # all stalled: SM idles
        return False
    run_warp(kernel, pick.first_tid, N_THREADS, c)   # one step
    pick.run -= 1
    if pick.run == 0:                            # now it stalls on VRAM
        start_load(pick, c)
    return True


@dataclass
class Report:                                    # what one run of a scoreboard cost
    ticks: int = 0                               # total ticks until every warp was done
    busy: int = 0                                # ticks in which the SM issued a step
    c: Counters = field(default_factory=Counters)


def all_done(board: list[Warp]) -> bool:
    return all(w.bursts == 0 for w in board)


def resident(n_warps: int) -> list[Warp]:        # a scoreboard of n resident warps, 8 threads each
    return [Warp(first_tid=i * WARP) for i in range(n_warps)]


# Run a scoreboard until all work is done: busy ticks against total.
def run_board(board: list[Warp]) -> Report:
    r = Report()                     # int ticks, int busy, Counters c
    while not all_done(board):
        if tick(board, r.ticks, r.c):
            r.busy += 1                          # SM issued a step
        r.ticks += 1                             # if not: idle tick
    return r                         # utilization = busy / ticks


def main() -> int:
    print("the four numbers of the slide: stall ticks per warp alone and with four resident,\n"
          "then the finish tick of warp 0 alone and with four resident")

    # ---- the slide ----
    # What one warp sees: its own stall ticks and its finish tick.
    alone = resident(1)                # one warp on the scoreboard
    four = resident(4)                 # four resident warps
    a = run_board(alone)               # 400 ticks, SM busy 25 percent
    f = run_board(four)                # 406 ticks, SM busy 98 percent
    print(a.c.stalls // 1)             # 300 stall ticks per warp
    print(f.c.stalls // 4)             # 300 again: hidden, not reduced
    print(alone[0].done_tick)          # 399
    print(four[0].done_tick)           # 399: not one tick sooner
    # four times the work in about the same time: throughput, not latency

    # every percent and per warp count below uses //, the integer division of the C++ run
    print(f"\nalone:          {a.ticks} ticks, SM busy {100 * a.busy // a.ticks} percent, "
          f"{a.c.steps} steps of work")
    print(f"four resident:  {f.ticks} ticks, SM busy {100 * f.busy // f.ticks} percent, "
          f"{f.c.steps} steps of work")

    eight = resident(8)                # past the break even
    e = run_board(eight)
    print(f"eight resident: {e.ticks} ticks, SM busy {100 * e.busy // e.ticks} percent, "
          f"{e.c.steps} steps of work")
    print("  finish ticks:" + "".join(f" {w.done_tick}" for w in eight))
    print(f"  stall ticks per warp: {e.c.stalls // 8}"
          " (memory waits only; the late warps also waited for a free step)")
    print("\nfour warps: four times the work, nobody finished sooner. eight warps: same throughput as four,\n"
          "and half of them finish about twice as late.")

    ok = (a.c.stalls == f.c.stalls // 4 and alone[0].done_tick == four[0].done_tick
          and f.c.steps == 4 * a.c.steps and eight[7].done_tick > four[3].done_tick)
    if not ok:
        print("error: the model does not hide latency the way the slide says")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
