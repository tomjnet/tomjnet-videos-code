#!/usr/bin/env python3
"""FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide, written out so the program runs.
@dataclass
class Topic:
    name: str


TOPICS = [
    "SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU",
    "TPUs and AI Accelerators in 7 Minutes",
    "PCIe, DMA and the Cost of Offload in 9 Minutes",
]
episodes = 0


def alive() -> bool:
    return episodes < 3  # three episodes, then the demo ends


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
    pipeline: deque[Topic] = deque()  # one stage per episode
    while alive():
        pipeline.append(next_lab_topic())  # next: SmartNICs and DPUs
        pipeline.append(viewer_request())  # one item per clock
        subscribe()  # deterministic benefit

    print(f"\nthe pipeline holds {len(pipeline)} topics, first in, first out:")
    i = 1
    while pipeline:
        print(f"  {i}. {pipeline.popleft().name}")
        i += 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
