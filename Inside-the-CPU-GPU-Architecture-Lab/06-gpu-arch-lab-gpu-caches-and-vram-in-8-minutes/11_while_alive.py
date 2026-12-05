#!/usr/bin/env python3
"""GPU Caches and VRAM in 8 Minutes - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py

The imaginary tomjnet.h of the slide, written out.
"""
import sys
from collections import deque
from dataclasses import dataclass

# import tomjnet


@dataclass
class Topic:
    name: str


TOPICS = [
    "GPU Scheduling and Latency Hiding in 8 Minutes",
    "GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal",
    "Branch Divergence in 7 Minutes: When GPU Threads Disagree",
]
episodes = 0


def alive() -> bool:
    return episodes < 3                              # three episodes, then the demo ends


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
    vram: deque[Topic] = deque()
    while alive():
        vram.append(next_gpu_topic())    # next: latency hiding
        vram.append(viewer_request())    # sequential, one line
        subscribe()                      # lifetime benefit

    print("queued in order, neighbours next to each other:")
    for t in vram:
        print(f"  {t.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
