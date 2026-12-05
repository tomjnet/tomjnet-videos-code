#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 5: the model: a warp that computes, then loads (Python version of 05_warp_model.cpp)

Run: python3 05_warp_model.py

The slide shows the Warp struct and eligible(). This program walks one warp, alone on the SM, through its
first 20 ticks and prints its state per tick, then finishes the run: the SM is busy COMPUTE ticks out of
every COMPUTE + MEM_WAIT. The numbers are parameters of the model, not facts about any GPU: change them.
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


# ---- the slide ----
# A resident warp on the scoreboard: compute a little, then load.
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


def main() -> int:
    w = Warp()                                   # one warp, alone on the SM
    c = Counters()
    lane_steps = 0                               # kernel calls: 8 lanes per step

    def kernel(tid: int, c: Counters) -> None:
        nonlocal lane_steps
        lane_steps += 1

    print(f"one warp alone: COMPUTE = {COMPUTE} steps, MEM_WAIT = {MEM_WAIT} ticks, {w.bursts} bursts")
    print("tick  state     run  wait  bursts left")
    busy = 0
    now = 0
    while w.bursts > 0:
        state = "stalled "
        if eligible(w):                          # the SM issues one lockstep step to it
            state = "compute "
            run_warp(kernel, w.first_tid, WARP, c)
            busy += 1
            w.run -= 1
            if w.run == 0:                       # compute is over: the load leaves for VRAM
                w.run = COMPUTE
                w.wait = MEM_WAIT
                c.mem_transactions += 1
        else:                                    # the load is one tick closer; the SM has nothing to do
            c.stalls += 1
            w.wait -= 1
            if w.wait == 0:
                w.bursts -= 1
                if w.bursts == 0:
                    w.done_tick = now
        if now < 20:
            pad = "   " if now < 10 else "  "
            print(f"{pad}{now}  {state}  {w.run}    {w.wait}     {w.bursts}")
        now += 1
    print("  (the pattern repeats until the last load is back)\n")

    # integer percent with //, as the C++ int division prints it
    print(f"ticks {now}, busy {busy}, SM busy {100 * busy // now} percent")
    print(f"c.steps = {c.steps}, c.mem_transactions = {c.mem_transactions}, "
          f"c.stalls = {c.stalls}, lane steps = {lane_steps}")
    print(f"last load back at tick {w.done_tick}: the SM waited with its only warp {c.stalls} ticks")

    ok = (busy * (COMPUTE + MEM_WAIT) == now * COMPUTE      # busy COMPUTE of every COMPUTE + MEM_WAIT ticks
          and c.steps * WARP == lane_steps and c.idle_lane_steps == 0)
    if not ok:
        print("error: the model lost a step")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
