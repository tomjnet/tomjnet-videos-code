#!/usr/bin/env python3
"""Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 11: thank you (Python version of 11_while_alive.cpp)

Run: python3 11_while_alive.py

The imaginary tomjnet.h of the slide, written out: topics pushed back to back sit in touching slots.
A Python list keeps only references, so the touching slots are shown with a ctypes array of fixed
32 byte slots, the size of one std::string (the Topic of the C++) on a 64 bit g++ build.
"""
import ctypes
import sys
from dataclasses import dataclass

# import tomjnet


@dataclass
class Topic:
    name: str


TOPICS = ["PCIe and the GPU boundary", "read a GPU kernel like hardware"]
episodes = 0


def alive() -> bool:
    return episodes < 2                          # two episodes are left in this lab, then the demo ends


def next_gpu_topic() -> Topic:
    global episodes
    topic = Topic(TOPICS[episodes])
    episodes += 1
    return topic


def viewer_request() -> Topic:
    return Topic(f"viewer request #{episodes}")


def subscribe() -> None:
    print("  subscribed to TomJNet")


class Slot(ctypes.Structure):                    # one packed topic: a fixed 32 byte name field
    _fields_ = [("name", ctypes.c_char * 32)]


def main() -> int:
    soa: list[Topic] = []
    while alive():
        soa.append(next_gpu_topic())       # next: the PCIe boundary
        soa.append(viewer_request())       # contiguous, one trip
        subscribe()                        # lifetime benefit

    print(f"topics queued: {len(soa)}")
    slots = (Slot * len(soa))()                  # the vector<Topic> buffer: one block, slot after slot
    for i, t in enumerate(soa):
        slots[i].name = t.name.encode("ascii")
    touching = True
    for i, t in enumerate(soa):
        print(f"  [{i}] {t.name}")
        if i > 0:
            prev = ctypes.addressof(slots[i - 1])
            here = ctypes.addressof(slots[i])
            touching = touching and here == prev + ctypes.sizeof(Slot)
    answer = "yes" if touching else "no"
    print(f"every topic starts where the previous one ended: {answer}, stride {ctypes.sizeof(Slot)} bytes")
    return 0 if touching else 1


if __name__ == "__main__":
    sys.exit(main())
