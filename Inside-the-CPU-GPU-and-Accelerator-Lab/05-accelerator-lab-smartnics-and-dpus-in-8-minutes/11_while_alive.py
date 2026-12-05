#!/usr/bin/env python3
"""SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py
"""
import sys
from dataclasses import dataclass


# the imaginary "tomjnet.h" of the slide
@dataclass
class Topic:
    name: str


TOPICS = ("TPUs and AI Accelerators",
          "PCIe, DMA and the Cost of Offload",
          "Latency vs Throughput: The Accelerator Trap")
episodes = 0


def alive() -> bool:
    return episodes < 3                       # three episodes, then the demo ends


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
    offloaded: list[Topic] = []
    while alive():
        offloaded.append(next_lab_topic())    # TPUs are next
        offloaded.append(viewer_request())    # steered to us
        subscribe()                           # zero host cycles

    print("offloaded to the next episodes, in order:")
    for t in offloaded:
        print(f"  {t.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
