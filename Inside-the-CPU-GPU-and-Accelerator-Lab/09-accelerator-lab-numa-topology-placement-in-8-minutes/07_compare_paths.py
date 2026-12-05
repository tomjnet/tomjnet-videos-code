#!/usr/bin/env python3
"""NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 7: local, remote and device to device (Python version of 07_compare_paths.cpp)

Run: python3 07_compare_paths.py
"""
import sys
from dataclasses import dataclass
from enum import IntEnum


# the graph of slide 5 and the path cost of slide 6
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


def transfer_us(src: Node, dst: Node, n_bytes: float = 1 << 20) -> float:
    """One transfer: hop latency plus bytes over the narrowest hop."""
    p = path_cost(src, dst)
    return p.ns / 1e3 + n_bytes / (p.gb_s * 1e9) * 1e6


def report(n_bytes: float, size_name: str) -> None:
    local = transfer_us(Node.NIC0, Node.MEM0, n_bytes)
    remote = transfer_us(Node.NIC0, Node.MEM1, n_bytes)
    p2p = transfer_us(Node.NIC0, Node.GPU0, n_bytes)
    bounce = transfer_us(Node.NIC0, Node.MEM0, n_bytes) + transfer_us(Node.MEM0, Node.GPU0, n_bytes)
    worst = transfer_us(Node.NIC0, Node.MEM1, n_bytes) + transfer_us(Node.MEM1, Node.GPU0, n_bytes)
    print(f"\n{size_name} leaving NIC0 (model, typical costs):")
    print(f"  {'local: NIC0 to MEM0':<36} {local:10.2f} us")
    print(f"  {'remote: NIC0 to MEM1':<36} {remote:10.2f} us  {remote / local:.2f}x local")
    print(f"  {'peer to peer: NIC0 to GPU0':<36} {p2p:10.2f} us")
    print(f"  {'bounce: NIC0, MEM0, GPU0':<36} {bounce:10.2f} us  {bounce / p2p:.2f}x p2p")
    print(f"  {'bounce on the wrong node: via MEM1':<36} {worst:10.2f} us  {worst / p2p:.2f}x p2p")


def main() -> int:
    local = transfer_us(Node.NIC0, Node.MEM0)     # stays on socket 0
    remote = transfer_us(Node.NIC0, Node.MEM1)    # crosses the socket link
    p2p = transfer_us(Node.NIC0, Node.GPU0)       # one switch, no host RAM
    bounce = transfer_us(Node.NIC0, Node.MEM0) + transfer_us(Node.MEM0, Node.GPU0)
    worst = transfer_us(Node.NIC0, Node.MEM1) + transfer_us(Node.MEM1, Node.GPU0)

    print(f"1 MiB: local {local:.1f} us, remote {remote:.1f} us, p2p {p2p:.1f} us, "
          f"bounce {bounce:.1f} us, worst {worst:.1f} us")

    report(64.0, "64 bytes, the hop count decides,")
    report(1024.0 * 1024.0, "1 MiB, the narrowest link decides,")
    report(64.0 * 1024.0 * 1024.0, "64 MiB, bandwidth only,")

    # peer to peer is only a win under one switch: GPU0 to GPU1 crosses two root complexes and the socket link
    print(f"\nGPU0 to GPU1, different sockets, 1 MiB: {transfer_us(Node.GPU0, Node.GPU1):.1f} us "
          f"against {p2p:.1f} us under one switch")
    print("real hardware is often worse than this model across sockets, or refuses peer to peer there")

    # the model must keep the order the slide claims
    return 0 if p2p <= local < remote < bounce < worst else 1


if __name__ == "__main__":
    sys.exit(main())
