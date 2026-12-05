#!/usr/bin/env python3
"""GPUs as System Accelerators in 7 Minutes - slide 9: thank you (Python version of 09_while_alive.cpp)

Run: python3 09_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide, made real so the program runs.
@dataclass
class Topic:
    name: str


TOPICS = [
    "FPGAs: pipelines and deterministic latency",
    "SmartNICs and DPUs: moving infrastructure off the CPU",
    "TPUs and AI accelerators",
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
    batch: deque[Topic] = deque()                    # the twin of std::queue
    while alive():
        batch.append(next_accelerator_topic())       # FPGAs and pipelines
        batch.append(viewer_request())               # amortize the launch
        subscribe()                                  # lifetime benefit

    print(f"one batch of {len(batch)} topics, launched once:")
    while batch:
        print(f"  {batch.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
