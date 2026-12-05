#!/usr/bin/env python3
"""NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 5: the topology as a graph (Python version of 05_topology_graph.cpp)

Run: python3 05_topology_graph.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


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


# typical costs per hop: edit them, they are not measurements
TOPO: list[Edge] = [
    Edge(Node.CPU0, Node.MEM0, 90, 100),   # local DRAM behind the memory controller
    Edge(Node.CPU1, Node.MEM1, 90, 100),
    Edge(Node.CPU0, Node.CPU1, 60, 20),    # inter socket link: UPI or xGMI
    Edge(Node.CPU0, Node.SW0, 250, 32),    # root port to a PCIe 4.0 x16 switch
    Edge(Node.SW0, Node.GPU0, 150, 32),
    Edge(Node.SW0, Node.NIC0, 150, 32),    # GPU0 and NIC0 share one switch
    Edge(Node.CPU1, Node.GPU1, 250, 32),   # a second GPU under the other socket
]


def main() -> int:
    print(f"dual socket host: {N} nodes, {len(TOPO)} edges (typical costs, not measurements)\n")
    print(f"{'from':<6} {'to':<6} {'hop ns':>10} {'GB per s':>12}")
    for e in TOPO:
        print(f"{e.a.name:<6} {e.b.name:<6} {e.ns:10.0f} {e.gb_s:12.0f}")

    # Who is connected to what: a device has exactly one way up, the sockets have one link between them.
    print("\nneighbours per node:")
    for n in Node:
        line = f"  {n.name:<5}:"
        for e in TOPO:
            if e.a == n:
                line += f" {e.b.name}"
            if e.b == n:
                line += f" {e.a.name}"
        print(line)

    # N nodes joined by N - 1 edges with no cycle: a tree, so there is one route between any two nodes.
    narrowest = TOPO[0]
    for e in TOPO:
        if e.gb_s < narrowest.gb_s:
            narrowest = e
    print(f"\n{len(TOPO)} edges for {N} nodes: a tree, one route between any two nodes")
    print(f"narrowest edge: {narrowest.a.name} to {narrowest.b.name} at {narrowest.gb_s:.0f} GB per second, "
          "the inter socket link")
    return 0 if len(TOPO) == N - 1 else 1


if __name__ == "__main__":
    sys.exit(main())
