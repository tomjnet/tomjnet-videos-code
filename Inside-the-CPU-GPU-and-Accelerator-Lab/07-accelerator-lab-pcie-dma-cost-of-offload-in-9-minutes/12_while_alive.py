#!/usr/bin/env python3
"""PCIe, DMA and the Cost of Offload in 9 Minutes - slide 12: thank you (Python version of 12_while_alive.cpp)

Run: python3 12_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide, made real so the program runs.
@dataclass
class Topic:
    name: str


TOPICS = [
    "Latency vs Throughput in 8 Minutes: The Accelerator Trap",
    "NUMA, Topology and Heterogeneous Placement in 8 Minutes",
    "Choose an Accelerator in 10 Minutes: The Final Design Lab",
]
episodes = 0


def alive() -> bool:
    return episodes < 3                              # three episodes, then the demo ends


def next_accelerator_topic() -> Topic:
    global episodes
    topic = Topic(TOPICS[episodes])
    episodes += 1
    return topic


def viewer_request() -> Topic:
    return Topic(f"viewer request #{episodes}")


def subscribe() -> None:
    print("  subscribed to TomJNet")


def main() -> int:
    lab: deque[Topic] = deque()                      # the twin of std::queue
    while alive():
        lab.append(next_accelerator_topic())         # latency vs throughput
        lab.append(viewer_request())                 # pinned, never paged
        subscribe()                                  # lifetime benefit

    print(f"queued topics: {len(lab)}")
    while lab:
        print(f"  {lab.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
