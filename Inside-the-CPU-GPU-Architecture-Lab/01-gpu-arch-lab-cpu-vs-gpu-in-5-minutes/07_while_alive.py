#!/usr/bin/env python3
"""CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 7: thank you (Python version of 07_while_alive.cpp)

Run: python3 07_while_alive.py
"""
import sys
from collections import deque
from dataclasses import dataclass


# The imaginary tomjnet.h of the slide: #include "tomjnet.h"
@dataclass
class Topic:
    name: str


TOPICS = ["SIMD, SIMT and parallel execution",
          "GPU cores, SMs and compute units",
          "warps, wavefronts and work groups"]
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
    todo: deque[Topic] = deque()                 # the twin of std::queue
    while alive():
        todo.append(next_gpu_topic())            # next: SIMD and SIMT
        todo.append(viewer_request())            # task parallel, welcome
        subscribe()                              # throughput for the channel

    print("queued topics, in order:")
    while todo:
        print(f"  {todo.popleft().name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
