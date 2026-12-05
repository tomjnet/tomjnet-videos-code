#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 14: thank you (Python version of 14_while_alive.cpp)

Run: python3 14_while_alive.py

The thank-you slide as a program. "tomjnet.h" is imaginary: the helpers below stand in for it. This
episode ends the GPU Architecture Lab, so the next topics are the first episodes of the NVIDIA CUDA Lab.
"""
import sys
from dataclasses import dataclass


# tomjnet.h
@dataclass
class Topic:
    name: str


TOPICS = ["NVIDIA CUDA Lab: install and verify", "NVIDIA CUDA Lab: the first kernel",
          "NVIDIA CUDA Lab: grids, blocks and threads"]
episodes = 0


def alive() -> bool:                             # three episodes, then the demo ends
    return episodes < 3


def next_cuda_lab_topic() -> Topic:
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
        warp.append(next_cuda_lab_topic())  # same ideas, real GPU
        warp.append(viewer_request())       # checklist in hand
        subscribe()                         # lifetime benefit

    print("topics in the warp:")
    for t in warp:
        print(f"  {t.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
