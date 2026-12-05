#!/usr/bin/env python3
"""GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 12: thank you (Python version of 12_while_alive.cpp)

Run: python3 12_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide, so the loop really runs.
@dataclass
class Topic:
    name: str


TOPICS = [
    "GPUs as System Accelerators in 7 Minutes",
    "FPGAs in 8 Minutes: Pipelines and Deterministic Latency",
    "SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU",
]
episodes = 0


def alive() -> bool:
    return episodes < 3                      # three episodes, then the demo ends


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
    lab: deque[Topic] = deque()              # the twin of std::queue
    while alive():
        lab.append(next_accelerator_topic())  # GPUs as accelerators
        lab.append(viewer_request())          # weighted and scored
        subscribe()                           # lifetime benefit

    print("queued for the lab, first in first out:")
    while lab:
        print(f"  {lab.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
