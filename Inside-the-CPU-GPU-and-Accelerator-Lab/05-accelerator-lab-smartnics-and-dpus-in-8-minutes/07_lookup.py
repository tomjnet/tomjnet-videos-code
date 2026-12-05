#!/usr/bin/env python3
"""SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 7: the lookup: first match wins (Python version of 07_lookup.cpp)

Run: python3 07_lookup.py
A portable model. The loop is linear in the number of rules; a card does the same match in one step
with a TCAM (all rows compared at once) or a hash table (exact matches).
"""
import sys
from dataclasses import dataclass, replace
from enum import Enum


@dataclass(frozen=True)
class Packet:
    src_ip: int      # uint32_t
    dst_port: int    # uint16_t
    proto: int       # uint8_t


class Action(Enum):
    DROP = "drop on the card"
    TO_QUEUE = "steer to a queue"
    TO_HOST = "send to the host kernel"


@dataclass
class Rule:
    dst_port: int    # match: exact, 0 means any port
    proto: int       # match: 6 TCP, 17 UDP, 0 means any
    action: Action
    queue: int
    hits: int


def lookup(table: list[Rule], p: Packet) -> int | None:
    """First match wins. On the card this is one TCAM or hash lookup at line rate:
    zero host CPU cycles, zero PCIe crossings. Returns the row index (the C++ returns a pointer)."""
    for i, r in enumerate(table):
        port = r.dst_port == 0 or r.dst_port == p.dst_port
        proto = r.proto == 0 or r.proto == p.proto
        if port and proto:
            r.hits += 1
            return i
    return None      # miss: the slow path decides


def show(table: list[Rule], p: Packet) -> None:
    head = f"  src host {p.src_ip & 255}  port {p.dst_port}  proto {p.proto}  ->  "
    i = lookup(table, p)
    if i is None:
        print(head + "miss: slow path")
        return
    r = table[i]
    line = f"{head}row {i}, {r.action.value}"
    if r.action is Action.TO_QUEUE:
        line += f" {r.queue}"
    print(line)


def main() -> int:
    table = [
        Rule(23, 6, Action.DROP, 0, 0),
        Rule(443, 6, Action.TO_QUEUE, 0, 0),
        Rule(5001, 17, Action.TO_QUEUE, 1, 0),
    ]
    packets = [
        Packet(0x0A000001, 443, 6), Packet(0x0A000002, 23, 6), Packet(0x0A000003, 5001, 17),
        Packet(0x0A000004, 443, 6), Packet(0x0A000005, 8080, 6), Packet(0x0A000006, 443, 17),
    ]

    print("exact rules only: an unknown service is a miss")
    for p in packets:
        show(table, p)

    print("\ncounters kept by the card")
    for i, r in enumerate(table):
        print(f"  row {i}: port {r.dst_port}, hits {r.hits}")

    # order matters: a wildcard row in front shadows every row behind it.
    # replace() copies each row, as the C++ copies the vector of structs.
    shadowed = [replace(r, hits=0) for r in table]
    shadowed.insert(0, Rule(0, 6, Action.TO_HOST, 0, 0))   # any TCP port: to the host
    print("\nthe same packets with a wildcard row (any TCP port) inserted in front")
    for p in packets:
        show(shadowed, p)
    print(f"  the drop rule for telnet has {shadowed[1].hits} hits now: the wildcard took its packets")

    # the cost the slide names: the model loops, the hardware does not
    print(f"\nworst case compares in this model: {len(table)} per packet (linear in the rules)")
    print("on the card: 1 lookup per packet whatever the table size (TCAM or hash)")

    # correctness check: six packets, two of them misses, so four hits in the first table
    hits = sum(r.hits for r in table)
    if hits != 4 or shadowed[1].hits != 0:
        print("FAILED: unexpected hit counters")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
