#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 7: one resident warp against many (Python version of 07_one_against_many.cpp)

Run: python3 07_one_against_many.py

The slide shows run_board(). This program runs the same work per warp with 1, 2, 4 and 8 resident warps and
prints how busy the SM was. The break even is 1 + MEM_WAIT / COMPUTE resident warps: past it, no gain.
One honest limit of the model: any number of loads may overlap, while real memory has a finite bandwidth.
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


# ---- what the slide assumes: the helpers and tick() of slide 6 ----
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


# ---- the slide ----
# Run a scoreboard until all work is done: busy ticks against total.
def run_board(board: list[Warp]) -> Report:
    r = Report()                     # int ticks, int busy, Counters c
    while not all_done(board):
        if tick(board, r.ticks, r.c):
            r.busy += 1                          # SM issued a step
        r.ticks += 1                             # if not: idle tick
    return r                         # utilization = busy / ticks


def main() -> int:
    break_even = 1 + MEM_WAIT // COMPUTE         # integer division, as in the C++ run
    print(f"COMPUTE = {COMPUTE} steps, MEM_WAIT = {MEM_WAIT} ticks, 50 bursts per warp")
    print(f"break even: 1 + MEM_WAIT / COMPUTE = {break_even} resident warps\n")
    print("resident  ticks  busy  idle  SM busy  steps per 100 ticks")

    ok = True
    last_util = 0.0
    for n in (1, 2, 4, 8):
        g_work[:] = [0] * N_THREADS
        board = resident(n)
        r = run_board(board)
        util = 100.0 * r.busy / r.ticks
        print(f"{n:8}{r.ticks:7}{r.busy:6}{r.ticks - r.busy:6}{util:8.1f}{100.0 * r.c.steps / r.ticks:12.1f}")

        # same work, same answer: every thread of every resident warp ran COMPUTE * 50 steps, the rest none
        for tid in range(N_THREADS):
            expected = COMPUTE * 50 if tid < n * WARP else 0
            if g_work[tid] != expected:
                ok = False
        if n == 1 and r.busy * (COMPUTE + MEM_WAIT) != r.ticks * COMPUTE:   # exactly 25 percent
            ok = False
        if util + 1e-9 < last_util:                                         # never gets worse here
            ok = False
        last_util = util
    print(f"\nup to {break_even} resident warps every new warp fills idle ticks; past it the stall is\n"
          "already hidden and the extra warps only wait for a free step")
    if not ok:
        print("error: a thread lost or gained steps")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
