#!/usr/bin/env python3
"""SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 4: match and action: the programmable data path (Python version of 04_match_action.cpp)

Run: python3 04_match_action.py
A portable model of one match and action table. It is not a device API: a real card is loaded
through its driver (tc flower, P4 runtime, an offloaded eBPF program), but the rows look like this.
"""
import struct
import sys
from dataclasses import dataclass
from enum import Enum


@dataclass
class Packet:
    """One packet header, as the parser of the card sees it."""
    src_ip: int      # uint32_t
    dst_port: int    # uint16_t
    proto: int       # uint8_t


class Action(Enum):
    DROP = "drop on the card"
    TO_QUEUE = "steer to a queue"
    TO_HOST = "send to the host kernel"


@dataclass
class Rule:
    """One row of the match and action table."""
    dst_port: int    # match: exact, 0 means any port
    proto: int       # match: 6 TCP, 17 UDP, 0 means any
    action: Action   # what the card does on a hit
    queue: int       # TO_QUEUE: which receive queue
    hits: int        # counter kept by the card


# The C++ struct Rule laid out with native alignment: uint16_t, uint8_t, a 4 byte enum,
# int and uint64_t. struct.calcsize adds the same padding the C++ compiler does.
RULE_LAYOUT = "@HBiiQ"


def ip_text(ip: int) -> str:
    return f"{(ip >> 24) & 255}.{(ip >> 16) & 255}.{(ip >> 8) & 255}.{ip & 255}"


def main() -> int:
    # the policy an operator would push from the control plane
    table = [
        Rule(23, 6, Action.DROP, 0, 0),        # telnet: filtered on the card
        Rule(443, 6, Action.TO_QUEUE, 0, 0),   # web traffic: queue 0
        Rule(5001, 17, Action.TO_QUEUE, 1, 0),  # market data: queue 1
        Rule(0, 0, Action.TO_HOST, 0, 0),      # anything else: the host decides
    ]

    print("match and action table (first match wins)")
    print("  row  dst_port  proto  action")
    for i, r in enumerate(table):
        port = "any     " if r.dst_port == 0 else f"{r.dst_port}" + ("     " if r.dst_port < 1000 else "    ")
        proto = "  any    " if r.proto == 0 else f"  {r.proto}" + ("      " if r.proto < 10 else "     ")
        line = f"  {i}    {port}{proto}{r.action.value}"
        if r.action is Action.TO_QUEUE:
            line += f" (queue {r.queue})"
        print(f"{line}, hits {r.hits}")

    # what the parser extracts from one packet: three header fields, nothing else
    p = Packet(0x0A000005, 5001, 17)
    print(f"\none parsed packet: src {ip_text(p.src_ip)}, dst_port {p.dst_port}, proto {p.proto} (UDP)")

    # the size of a row is what decides how many flows fit on the card
    row = struct.calcsize(RULE_LAYOUT)
    print(f"\nsizeof(Rule) in this model: {row} bytes")
    print(f"rows in 1 MiB of table memory: {(1024 * 1024) // row}")
    print("a real card holds from thousands to a few million entries: check the data sheet")
    return 0


if __name__ == "__main__":
    sys.exit(main())
