#!/usr/bin/env python3
"""TPUs and AI Accelerators in 7 Minutes - slide 9: thank you (Python version of 09_while_alive.cpp)

Run: python3 09_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide, so the loop really runs.
@dataclass
class Topic:
    name: str


TOPICS = [
    "PCIe, DMA and the Cost of Offload",
    "Latency vs Throughput: The Accelerator Trap",
    "NUMA, Topology and Heterogeneous Placement",
]
episodes = 0


def alive() -> bool:
    return episodes < 3                      # three episodes, then the demo ends


def next_lab_topic() -> Topic:
    global episodes
    topic = Topic(TOPICS[episodes])
    episodes += 1
    return topic


def viewer_request() -> Topic:
    return Topic(f"viewer request #{episodes}")


def subscribe() -> None:
    print("  subscribed to TomJNet")


def main() -> int:
    offload: deque[Topic] = deque()          # work waiting for a device (the twin of std::queue)
    while alive():
        offload.append(next_lab_topic())     # PCIe, DMA, offload cost
        offload.append(viewer_request())     # batched with the rest
        subscribe()                          # no quantization error

    print("queued for the next episodes, first in first out:")
    while offload:
        print(f"  {offload.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
