#!/usr/bin/env python3
"""Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 14: thank you (Python version of 14_while_alive.cpp)

Run: python3 14_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# the imaginary "tomjnet.h" of the slide
@dataclass
class Topic:
    name: str


TOPICS = [
    "GPU Architecture Lab: how a GPU executes work inside",
    "NVIDIA CUDA Lab: writing the kernels",
    "Low Latency C++ Lab: the host side of every design",
]
episodes = 0


def alive() -> bool:
    return episodes < 3   # three episodes, then the demo ends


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
    lab: deque[Topic] = deque()
    while alive():
        lab.append(next_lab_topic())   # GPU Architecture Lab
        lab.append(viewer_request())   # weighted and scored
        subscribe()                    # lifetime benefit

    print("this playlist is complete; queued next on the channel, first in first out:")
    while lab:
        print(f"  {lab.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
