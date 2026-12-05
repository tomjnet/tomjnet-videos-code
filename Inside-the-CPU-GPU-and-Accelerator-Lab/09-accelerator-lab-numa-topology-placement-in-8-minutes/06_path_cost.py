#!/usr/bin/env python3
"""NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 6: the cost of a path (Python version of 06_path_cost.cpp)

Run: python3 06_path_cost.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# the graph of slide 5
class Node(IntEnum):
    MEM0 = 0
    CPU0 = 1
    CPU1 = 2
    MEM1 = 3
    SW0 = 4
    GPU0 = 5
    NIC0 = 6
    GPU1 = 7


N = len(Node)


@dataclass(frozen=True)
class Edge:
    a: Node
    b: Node
    ns: float
    gb_s: float


TOPO: list[Edge] = [
    Edge(Node.CPU0, Node.MEM0, 90, 100),   # local DRAM behind the memory controller
    Edge(Node.CPU1, Node.MEM1, 90, 100),
    Edge(Node.CPU0, Node.CPU1, 60, 20),    # inter socket link: UPI or xGMI
    Edge(Node.CPU0, Node.SW0, 250, 32),    # root port to a PCIe 4.0 x16 switch
    Edge(Node.SW0, Node.GPU0, 150, 32),
    Edge(Node.SW0, Node.NIC0, 150, 32),    # GPU0 and NIC0 share one switch
    Edge(Node.CPU1, Node.GPU1, 250, 32),   # a second GPU under the other socket
]


@dataclass
class Path:
    ns: float = 1e18      # sum of the hop latencies
    gb_s: float = 1e18    # narrowest hop


def path_cost(src: Node, dst: Node) -> Path:
    best = [Path() for _ in range(N)]
    best[src].ns = 0
    for _ in range(N):                          # O(N * E), tiny here
        for e in TOPO:
            for a, b in ((e.a, e.b), (e.b, e.a)):   # an edge works in both directions
                if best[a].ns + e.ns < best[b].ns:
                    best[b] = Path(best[a].ns + e.ns, min(best[a].gb_s, e.gb_s))
    return best[dst]


def main() -> int:
    routes = [(Node.NIC0, Node.MEM0), (Node.NIC0, Node.MEM1), (Node.NIC0, Node.GPU0), (Node.NIC0, Node.GPU1),
              (Node.GPU0, Node.GPU1), (Node.MEM0, Node.MEM1), (Node.CPU0, Node.MEM1)]
    print(f"{'from':<6} {'to':<6} {'sum ns':>10} {'narrowest GB per s':>20}")
    for src, dst in routes:
        p = path_cost(src, dst)
        print(f"{src.name:<6} {dst.name:<6} {p.ns:10.0f} {p.gb_s:20.0f}")
    print("\nevery route that crosses CPU0 to CPU1 inherits the 20 GB per second of the socket link")

    # A route costs the same in both directions: the check that makes the program fail if the model breaks.
    bad = 0
    for a in Node:
        for b in Node:
            ab = path_cost(a, b)
            ba = path_cost(b, a)
            if ab.ns != ba.ns or ab.gb_s != ba.gb_s:
                bad += 1
    print(f"symmetry check over {N * N} pairs: {'ok' if bad == 0 else 'FAILED'}")
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
