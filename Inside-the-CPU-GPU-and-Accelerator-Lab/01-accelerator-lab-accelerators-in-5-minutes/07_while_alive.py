#!/usr/bin/env python3
"""Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 7: thank you (Python version of 07_while_alive.cpp)

Run: python3 07_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# the imaginary "tomjnet.h" of the slide
@dataclass
class Topic:
    name: str


TOPICS = [
    "GPU, FPGA, SmartNIC, DPU or TPU? Device Classes",
    "GPUs as System Accelerators",
    "FPGAs: Pipelines and Deterministic Latency",
]
episodes = 0


def alive() -> bool:
    return episodes < 3                          # three episodes, then the demo ends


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
    offload: deque[Topic] = deque()              # the twin of std::queue
    while alive():
        offload.append(next_accelerator_topic())  # GPU, FPGA, DPU, TPU
        offload.append(viewer_request())          # host orchestrates
        subscribe()                               # lifetime benefit

    print("queued for the next episodes, first in first out:")
    while offload:
        print(f"  {offload.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
