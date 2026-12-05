#!/usr/bin/env python3
"""GPU Scheduling and Latency Hiding in 8 Minutes - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py

The slide includes an imaginary "tomjnet.h". Here it is made real: a topic is a kernel, so run_block and
run_warp of the simulator can run it. Three episodes, then the demo ends.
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


# ---- the imaginary tomjnet.h ----
@dataclass
class Topic:                                     # a topic is a kernel: kernel(tid, c)
    name: str

    def __call__(self, tid: int, c: Counters) -> None:
        if tid == 0:
            print(f"  {self.name}")              # thread 0 announces it, the other lanes stay quiet


TOPICS = ["GPU Occupancy: Useful Metric, Not the Goal",
          "Branch Divergence: When GPU Threads Disagree",
          "Memory Coalescing: Fewer, Bigger Transactions"]
episodes = 0


def alive() -> bool:                             # three episodes, then the demo ends
    return episodes < 3


def next_gpu_topic() -> Topic:
    global episodes
    topic = Topic("next episode: " + TOPICS[episodes])
    episodes += 1
    return topic


def viewer_request() -> Topic:
    return Topic(f"viewer request #{episodes}")


def subscribe() -> None:
    print("  subscribed to TomJNet")


def main() -> int:
    c = Counters()
    while alive():
        run_block(next_gpu_topic(), 256, c)      # occupancy is next
        run_warp(viewer_request(), 0, WARP, c)   # never left stalled
        subscribe()                              # stay eligible
    print(f"c.steps = {c.steps} (three blocks of 256 threads = 32 warps each, plus three single warps)")
    return 0 if c.steps == 3 * (256 // WARP + 1) else 1


if __name__ == "__main__":
    sys.exit(main())
