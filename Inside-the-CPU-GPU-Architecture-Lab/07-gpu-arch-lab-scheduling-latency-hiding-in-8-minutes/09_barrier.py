#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 9: dependency stalls cannot be hidden (Python version of 09_barrier.cpp)

Run: python3 09_barrier.py

The slide shows eligible_b(): with a barrier after every burst a warp that is ahead of the others is not
eligible, so the SM finds nothing to swap in while the slowest load travels. This program runs four resident
warps without and with the barrier and prints ticks, idle ticks and how busy the SM was.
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


# ---- the slide ----
# A barrier: nobody starts burst k + 1 until every warp ended burst k.
def eligible_b(w: Warp, board: list[Warp]) -> bool:
    most = max(o.bursts for o in board)          # most bursts still to do
    return eligible(w) and w.bursts == most      # ahead of the rest: wait
# four resident warps, no barrier:  406 ticks, SM busy 98 percent
# a barrier after every burst:      700 ticks, SM busy 57 percent


# ---- what the slide assumes ----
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


# tick() of slide 6 with one change: with barrier = True the scan asks eligible_b() instead of eligible()
def tick(board: list[Warp], now: int, c: Counters, barrier: bool) -> bool:
    pick: Warp | None = None
    for w in board:                              # the scoreboard scan
        if pick is None and (eligible_b(w, board) if barrier else eligible(w)):   # first eligible wins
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


# run_board() of slide 7, with the barrier switch passed on to tick()
def run_board(board: list[Warp], barrier: bool) -> Report:
    r = Report()                     # int ticks, int busy, Counters c
    while not all_done(board):
        if tick(board, r.ticks, r.c, barrier):
            r.busy += 1                          # SM issued a step
        r.ticks += 1                             # if not: idle tick
    return r                         # utilization = busy / ticks


def print_run(name: str, r: Report, n_warps: int) -> None:
    # integer percent and per warp count with //, as the C++ run prints them
    print(f"{name}{r.ticks} ticks, idle {r.ticks - r.busy}, SM busy {100 * r.busy // r.ticks}"
          f" percent, stall ticks per warp {r.c.stalls // n_warps}")


def main() -> int:
    print(f"four resident warps, COMPUTE = {COMPUTE}, MEM_WAIT = {MEM_WAIT}, 50 bursts each\n")
    free_run = resident(4)
    with_barrier = resident(4)
    f = run_board(free_run, False)
    b = run_board(with_barrier, True)
    print_run("no barrier:                   ", f, len(free_run))
    print_run("a barrier after every burst:  ", b, len(with_barrier))

    print(f"\nsame work ({f.c.steps} and {b.c.steps} steps), same memory waits per warp, but with the\n"
          "barrier the scoreboard has no eligible warp while the last load of each round travels:\n"
          f"{b.ticks - b.busy} idle ticks instead of {f.ticks - f.busy}. A host sync is the same stall on a larger scale.")

    ok = f.c.steps == b.c.steps and b.ticks > f.ticks and f.c.stalls == b.c.stalls
    if not ok:
        print("error: the barrier changed the work instead of the waiting")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
