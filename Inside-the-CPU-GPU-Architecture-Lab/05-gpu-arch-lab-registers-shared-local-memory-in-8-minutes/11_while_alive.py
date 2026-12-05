#!/usr/bin/env python3
"""GPU Registers and Shared Memory in 8 Minutes - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py

The thank-you slide as a program. "tomjnet.h" is imaginary: the helpers below stand in for it.
"""
import sys
from dataclasses import dataclass


# tomjnet.h
@dataclass
class Topic:
    name: str


TOPICS = ["GPU Caches and VRAM in 8 Minutes",
          "GPU Scheduling and Latency Hiding in 8 Minutes",
          "GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal"]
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
    tile: list[Topic] = []
    while alive():
        tile.append(next_gpu_topic())            # next: caches and VRAM
        tile.append(viewer_request())            # load once, reuse
        subscribe()                              # lifetime benefit

    print("topics in the tile:")
    for t in tile:
        print(f"  {t.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
