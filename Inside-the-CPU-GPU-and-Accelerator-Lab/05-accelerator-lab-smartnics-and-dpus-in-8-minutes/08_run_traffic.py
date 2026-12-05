#!/usr/bin/env python3
"""SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 8: filter and steer: run the traffic (Python version of 08_run_traffic.cpp)

Run: python3 08_run_traffic.py
A portable model of a SmartNIC data plane with a control plane behind it. The table starts empty:
the first packet of every service misses, goes up the slow path and comes back as a rule.
"""
import sys
from dataclasses import dataclass
from enum import Enum


@dataclass(frozen=True)
class Packet:
    src_ip: int      # uint32_t
    dst_port: int    # uint16_t
    proto: int       # uint8_t


class Action(Enum):
    DROP = "drop on the card"
    TO_QUEUE = "steer to queue"
    TO_HOST = "send to the host kernel"


@dataclass
class Rule:
    dst_port: int    # match: exact, 0 means any port
    proto: int       # match: 6 TCP, 17 UDP, 0 means any
    action: Action
    queue: int
    hits: int


class MT19937:
    """std::mt19937, written out. Python's random module uses the same generator but seeds it
    another way (init_by_array), so it would not give the packets of the C++ run.
    This class seeds like std::mt19937(seed) and returns the same 32 bit numbers."""

    def __init__(self, seed: int) -> None:
        self.mt = [0] * 624
        self.mt[0] = seed & 0xFFFFFFFF
        for i in range(1, 624):
            prev = self.mt[i - 1]
            self.mt[i] = (1812433253 * (prev ^ (prev >> 30)) + i) & 0xFFFFFFFF
        self.index = 624

    def _twist(self) -> None:
        mt = self.mt
        for i in range(624):
            y = (mt[i] & 0x80000000) | (mt[(i + 1) % 624] & 0x7FFFFFFF)
            mt[i] = mt[(i + 397) % 624] ^ (y >> 1) ^ (0x9908B0DF if y & 1 else 0)
        self.index = 0

    def __call__(self) -> int:
        if self.index >= 624:
            self._twist()
        y = self.mt[self.index]
        self.index += 1
        y ^= y >> 11
        y ^= (y << 7) & 0x9D2C5680
        y ^= (y << 15) & 0xEFC60000
        y ^= y >> 18
        return y


def lookup(table: list[Rule], p: Packet) -> Rule | None:
    for r in table:
        port = r.dst_port == 0 or r.dst_port == p.dst_port
        proto = r.proto == 0 or r.proto == p.proto
        if port and proto:
            r.hits += 1
            return r
    return None


def control_plane(p: Packet) -> Rule:
    """The software that knows the policy. It runs once per new service, not per packet."""
    if p.dst_port == 23 and p.proto == 6:
        return Rule(p.dst_port, p.proto, Action.DROP, 0, 0)
    if p.dst_port == 443 and p.proto == 6:
        return Rule(p.dst_port, p.proto, Action.TO_QUEUE, 0, 0)
    if p.dst_port == 5001 and p.proto == 17:
        return Rule(p.dst_port, p.proto, Action.TO_QUEUE, 1, 0)
    return Rule(p.dst_port, p.proto, Action.TO_HOST, 0, 0)   # unknown service: the host kernel keeps it


def make_traffic(n: int) -> list[Packet]:
    """Five services with fixed weights, applied by hand to the raw mt19937 output as in the C++."""
    rng = MT19937(20260917)
    traffic: list[Packet] = []
    for _ in range(n):
        pick = rng() % 100
        src = 0x0A000000 + rng() % 250 + 1
        if pick < 50:
            traffic.append(Packet(src, 443, 6))      # 50 percent web
        elif pick < 80:
            traffic.append(Packet(src, 5001, 17))    # 30 percent market data
        elif pick < 90:
            traffic.append(Packet(src, 23, 6))       # 10 percent telnet scans
        elif pick < 96:
            traffic.append(Packet(src, 22, 6))       #  6 percent ssh
        else:
            traffic.append(Packet(src, 8080, 6))     #  4 percent an unknown service
    return traffic


def percent(part: int, whole: int) -> float:
    return 100.0 * part / whole


def main() -> int:
    # the full 100000 packets of the C++ run: pure Python still finishes in well under a second
    traffic = make_traffic(100000)
    table: list[Rule] = []            # empty: the control plane fills it
    to_host_kernel = 0
    dropped_on_card = 0
    steered = [0, 0]
    misses = 0

    # data plane: every packet. control plane: only the misses
    for p in traffic:
        r = lookup(table, p)
        if r is None:                         # miss: slow path
            to_host_kernel += 1               # one PCIe crossing
            table.append(control_plane(p))    # install the rule
            misses += 1
        elif r.action is Action.DROP:
            dropped_on_card += 1              # host never saw it
        elif r.action is Action.TO_QUEUE:
            steered[r.queue] += 1             # DMA to the app queue
        else:
            to_host_kernel += 1               # policy: host decides

    total = len(traffic)
    on_card = dropped_on_card + steered[0] + steered[1]
    print(f"first packet: src 10.0.0.{traffic[0].src_ip & 255}, port {traffic[0].dst_port}")
    print(f"packets: {total}, rules installed by the control plane: {len(table)}"
          f" (one miss each: {misses} misses)\n")

    print("table after the run")
    for i, r in enumerate(table):
        line = f"  row {i}: port {r.dst_port} proto {r.proto} -> {r.action.value}"
        if r.action is Action.TO_QUEUE:
            line += f" {r.queue}"
        print(f"{line}, hits {r.hits}")

    # :g prints a float the way std::cout does by default (six significant digits)
    print(f"\nhandled on the card:        {on_card} ({percent(on_card, total):g} percent)")
    print(f"  dropped, never crossed PCIe: {dropped_on_card}")
    print(f"  steered by DMA to queue 0:   {steered[0]}")
    print(f"  steered by DMA to queue 1:   {steered[1]}")
    print(f"reached the host kernel:    {to_host_kernel} ({percent(to_host_kernel, total):g} percent)")

    # the claim of the slide as arithmetic. 1 microsecond of kernel work per packet is a typical
    # order of magnitude, not a measurement: put in the number you measure on your own host.
    kernel_us_per_packet = 1.0
    packets_per_second = 1000000.0
    cores_before = kernel_us_per_packet * packets_per_second / 1000000.0
    cores_after = cores_before * to_host_kernel / total
    print(f"\nmodel: {kernel_us_per_packet:g} microsecond of host kernel work per packet (typical),"
          " 1000000 packets per second")
    print(f"  host cores busy with packets, no offload:   {cores_before:g}")
    print(f"  host cores busy with packets, with offload: {cores_after:g}")
    print(f"  cores given back to the application:        {cores_before - cores_after:g}")

    # correctness check: every packet is counted exactly once, and one miss installs one rule
    if on_card + to_host_kernel != total or misses != len(table):
        print("FAILED: a packet was lost or counted twice")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
