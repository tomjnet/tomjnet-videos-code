#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 6: one tick of the scheduler (Python version of 06_scheduler_tick.cpp)

Run: python3 06_scheduler_tick.py

The slide shows tick(). This program prints the scoreboard tick by tick, first with one resident warp and
then with four: C = the warp got the step, s = stalled on memory, r = eligible but not picked this tick.
With one warp the SM idles while the load travels; with four, a stalled warp is swapped for an eligible one.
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


# ---- the slide ----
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


def trace(n_warps: int) -> int:
    """24 ticks of a scoreboard of n resident warps, one text row per warp plus the SM row; returns the busy ticks."""
    ticks = 24
    board = [Warp(first_tid=i * WARP) for i in range(n_warps)]

    rows = ["" for _ in board]
    sm = ""
    c = Counters()
    busy = 0
    for now in range(ticks):
        expect = -1                              # the scan rule of tick(): the first eligible warp
        state: list[str] = []
        for i, w in enumerate(board):
            if expect < 0 and eligible(w):
                expect = i
            state.append("s" if w.wait > 0 else "r")
        issued = tick(board, now, c)
        who = "."
        for i in range(len(board)):
            picked = issued and i == expect
            rows[i] += "C" if picked else state[i]
            if picked:
                who = str(expect)
        sm += who
        if issued:
            busy += 1
    print(f"{n_warps} resident warp{'' if n_warps == 1 else 's'}, first {ticks} ticks")
    for i, row in enumerate(rows):
        print(f"  warp {i}  {row}")
    print(f"  SM      {sm}   ('.' = idle tick)")
    print(f"  busy {busy} of {ticks} ticks, c.steps = {c.steps}, "
          f"c.mem_transactions = {c.mem_transactions}, c.stalls = {c.stalls}\n")
    return busy


def main() -> int:
    print("C = got the step, s = stalled on memory, r = eligible but not picked\n")
    alone = trace(1)
    four = trace(4)
    print("the loads of different warps count down in the same tick: memory works in parallel with the\n"
          "execution units, so the SM always finds an eligible warp once four are resident")

    ok = alone == 6 and four == 24               # 2 of every 8 ticks alone; every tick with four
    if not ok:
        print(f"error: unexpected busy counts {alone} and {four}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
