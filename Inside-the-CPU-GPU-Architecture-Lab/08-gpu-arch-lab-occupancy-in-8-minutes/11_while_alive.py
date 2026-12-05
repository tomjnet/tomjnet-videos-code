#!/usr/bin/env python3
"""GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py

The thank-you slide as a program. "tomjnet.h" is imaginary: the helpers below stand in for it.
"""
import sys
from dataclasses import dataclass


# tomjnet.h
@dataclass
class Topic:
    name: str


TOPICS = ["Branch Divergence in 7 Minutes: When GPU Threads Disagree",
          "Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions",
          "PCIe and the GPU Boundary in 7 Minutes"]
episodes = 0


def alive() -> bool:                             # three episodes, then the demo ends
    return episodes < 3


def next_gpu_topic() -> Topic:
    global episodes
    topic = Topic(TOPICS[episodes])
    episodes += 1
    return topic


def viewer_request() -> Topic:
    return Topic(f"viewer request #{episodes}")


def subscribe() -> None:
    print("  subscribed to TomJNet")


def main() -> int:
    warp: list[Topic] = []
    while alive():
        warp.append(next_gpu_topic())            # next: branch divergence
        warp.append(viewer_request())            # same kernel, new data
        subscribe()                              # lifetime benefit

    print("topics in the warp:")
    for t in warp:
        print(f"  {t.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
