#!/usr/bin/env python3
"""NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# the imaginary "tomjnet.h" of the slide
@dataclass
class Topic:
    name: str


TOPICS = ("Choose an Accelerator: The Final Design Lab",
          "GPU Architecture Lab: how a GPU executes work inside",
          "NVIDIA CUDA Lab: writing the kernels")
episodes = 0


def alive() -> bool:
    return episodes < 3                       # three episodes, then the demo ends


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
    offload: deque[Topic] = deque()           # the twin of std::queue
    while alive():
        offload.append(next_accelerator_topic())  # choose the device
        offload.append(viewer_request())          # placed on your node
        subscribe()                               # lifetime benefit

    print("queued for the next episodes, first in first out:")
    while offload:
        print(f"  {offload.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
