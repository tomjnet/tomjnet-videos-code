#!/usr/bin/env python3
"""NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 9: place the thread and the buffer (Python version of 09_place_thread.cpp)

Run: python3 09_place_thread.py
"""
import os
import sys

CPU_SETSIZE = 1024   # the glibc cpu_set_t limit the C++ sample filters on


def parse_cpulist(text: str) -> list[int]:
    """Turn "16-31,48-63", as the kernel prints it in a cpulist file, into a list of CPU numbers. Portable."""
    cpus: list[int] = []
    i = 0

    def is_digit() -> bool:
        return i < len(text) and "0" <= text[i] <= "9"

    def number() -> int:
        nonlocal i
        v = 0
        while is_digit():
            v = v * 10 + (ord(text[i]) - ord("0"))
            i += 1
        return v

    while is_digit():
        first = number()
        last = first
        if i < len(text) and text[i] == "-":
            i += 1
            last = number()
        cpus.extend(range(first, last + 1))
        if i < len(text) and text[i] == ",":
            i += 1
    return cpus


def read_int(path: str) -> int:
    try:
        with open(path, encoding="ascii") as f:
            return int(f.read().split()[0])
    except (OSError, ValueError, IndexError):
        return -1                                # no such file: the same answer as "no NUMA information"


def cpus_of_node(node: int) -> list[int]:
    try:
        with open(f"/sys/devices/system/node/node{node}/cpulist", encoding="ascii") as f:
            text = f.readline()
    except OSError:
        text = ""
    cpus = [cpu for cpu in parse_cpulist(text) if cpu < CPU_SETSIZE]
    if not cpus:                                 # no node directory: every CPU is local
        n = os.cpu_count() or 1
        cpus = list(range(n))
    return cpus


def first_pci_device() -> str:
    """The first PCIe device that sysfs lists, as "0000:41:00.0". Empty on WSL and on many virtual machines."""
    try:
        with os.scandir("/sys/bus/pci/devices") as it:
            for entry in it:
                return entry.name
    except OSError:
        pass
    return ""


def current_cpu() -> int:
    """sched_getcpu() through the C library: the os module has no twin of it."""
    try:
        import ctypes
        return int(ctypes.CDLL(None).sched_getcpu())
    except (OSError, AttributeError):
        return -1


def run_on_linux() -> None:
    bdf = first_pci_device()
    if not bdf:
        print("no PCIe device in sysfs (WSL or a virtual machine): real hardware lists them all")
    else:
        print(f"device: {bdf}")

    # the node of the device, then run and allocate on that node
    node = read_int(f"/sys/bus/pci/devices/{bdf}/numa_node")
    print(f"numa_node says {node}")
    if node < 0:
        node = 0                                 # -1: a single node machine
    try:
        os.sched_setaffinity(0, cpus_of_node(node))   # 1 system call, then we stay
    except OSError:
        pass                                     # the C++ sample ignores a refusal too
    # first touch: a page lands on the node of the thread that writes it
    buffer = bytearray(64 << 20)                 # written here, so local
    # the same from the shell, with no code change:
    # numactl --cpunodebind=1 --membind=1 ./feed_handler

    try:
        now = os.sched_getaffinity(0)
        print(f"thread may run on {len(now)} CPUs of node {node}, now on CPU {current_cpu()}")
    except OSError:
        print("sched_getaffinity was refused: on real hardware the mask is the cpulist of the node")
    buffer[len(buffer) // 2] = 1
    print(f"buffer of {len(buffer) >> 20} MiB written by this thread: first touch put its pages on node {node}")
    print("check on real hardware: numastat -p PID, or the N0= and N1= fields of /proc/PID/numa_maps")


def main() -> int:
    print(f'cpulist parser: "16-31,48-63" is {len(parse_cpulist("16-31,48-63"))} CPUs, '
          f'"0-7" is {len(parse_cpulist("0-7"))} CPUs')

    if sys.platform.startswith("linux"):
        run_on_linux()
    else:
        print("this sample needs Linux: it would read numa_node of a PCIe device, pin the thread to the\n"
              "CPUs of that node with sched_setaffinity and first touch a 64 MiB buffer there")
    return 0


if __name__ == "__main__":
    sys.exit(main())
