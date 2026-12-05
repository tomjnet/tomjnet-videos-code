#!/usr/bin/env python3
"""PCIe and the GPU Boundary in 7 Minutes - slide 6: three sizes: who dominates (Python version of 06_three_sizes.cpp)

Run: python3 06_three_sizes.py

The same saxpy timeline for 4 KiB, 1 MiB and 16 MiB per array. Small jobs are all setup, large jobs are
all bandwidth, and the kernel never dominates because it does one operation per element it moved.
Typical orders of magnitude, not measurements: change the Link parameters and read your own table.
"""
import sys
from collections.abc import Callable
from dataclasses import dataclass

WARP = 8                                         # lanes per warp in the model (32 on NVIDIA, for example)


@dataclass
class Counters:                                  # what the hardware would pay; kernels and helpers bump them
    steps: int = 0                               # instructions issued to the warp (one per lockstep step)
    idle_lane_steps: int = 0                     # lane was masked off while the warp ran a step
    mem_transactions: int = 0                    # trips to global memory
    stalls: int = 0                              # steps a warp waited on memory
    # Python ints never wrap, so every count matches the std::uint64_t counters of the C++ run


@dataclass
class Lane:                                      # one SIMT thread of the warp
    tid: int = 0
    active: bool = True


Mask = list[bool]                                # which lanes take the current step, WARP entries
Kernel = Callable[[int, Counters], None]         # kernel(tid, c)


def run_warp(kernel: Kernel, first_tid: int, n_threads: int, c: Counters) -> None:
    for lane in range(WARP):                     # lockstep: same kernel, tid differs per lane
        tid = first_tid + lane
        if tid < n_threads:
            kernel(tid, c)                       # padded lanes past n_threads do nothing
        else:
            c.idle_lane_steps += 1
    c.steps += 1


def run_block(kernel: Kernel, n_threads: int, c: Counters) -> None:
    for first in range(0, n_threads, WARP):      # a block of threads is cut into warps
        run_warp(kernel, first, n_threads, c)


# ---- the link model of slide 4 ----
@dataclass
class Link:                         # typical values, not measurements
    setup_us: float = 20.0          # driver call plus DMA setup
    gb_per_s: float = 32.0          # PCIe 4.0 x16: 16 lanes, 2 each
    staging_gb_per_s: float = 10.0  # pageable only: CPU copy to pinned


def copy_ms(link: Link, n_bytes: float, pinned: bool) -> float:
    ms = link.setup_us / 1e3 + n_bytes / (link.gb_per_s * 1e9) * 1e3
    if not pinned:
        ms += n_bytes / (link.staging_gb_per_s * 1e9) * 1e3
    return ms                       # one PCIe crossing, either way


# ---- the device, as two parameters ----
LAUNCH_US = 5.0                     # a kernel launch: a few microseconds
STEP_NS = 0.25                      # one warp step of saxpy: 8 floats, 96 bytes of traffic at about 400 GB/s
SIZEOF_FLOAT = 4                    # sizeof(float) of the C++ run: the arrays are 32 bit floats on the GPU


@dataclass
class Stages:                       # all in milliseconds
    upload_ms: float = 0.0
    kernel_ms: float = 0.0
    download_ms: float = 0.0


# Pure Python pays about a microsecond per simulated thread, so the simulator really runs a slice of at
# most SIM_THREADS threads and the counters are multiplied by n // SIM_THREADS. Every warp of saxpy is a
# full warp (each n is a power of two, a multiple of WARP), so the scaled counts are exact integers, the
# same numbers the C++ run counts thread by thread.
SIM_THREADS = 8192


def simulated_threads(n: int) -> int:
    n_sim = min(n, SIM_THREADS)
    if n % n_sim != 0 or n_sim % WARP != 0:
        raise ValueError(f"{n} threads cannot be scaled from a slice of {n_sim}")
    return n_sim


def scaled(c: Counters, factor: int) -> Counters:
    return Counters(steps=c.steps * factor, idle_lane_steps=c.idle_lane_steps * factor,
                    mem_transactions=c.mem_transactions * factor, stalls=c.stalls * factor)


# the body of slide 5 as a function: upload x and y once, run `passes` kernels in VRAM, download y once
def timeline(pcie: Link, n: int, passes: int, pinned: bool) -> Stages:
    n_bytes = float(n * SIZEOF_FLOAT)
    a = 0.5
    n_sim = simulated_threads(n)                       # the slice the simulator really runs
    x = [1.0] * n_sim                                  # doubles in Python; 1, 2 and halves stay exact
    y = [2.0] * n_sim

    def saxpy(tid: int, c: Counters) -> None:
        y[tid] = a * x[tid] + y[tid]

    s = Stages()
    s.upload_ms = 2 * copy_ms(pcie, n_bytes, pinned)   # x and y: 2 crossings
    sim = Counters()
    for _ in range(passes):
        run_block(saxpy, n_sim, sim)
    c = scaled(sim, n // n_sim)                        # the counters of all n threads
    s.kernel_ms = passes * LAUNCH_US / 1e3 + c.steps * STEP_NS / 1e6   # one launch per pass
    s.download_ms = copy_ms(pcie, n_bytes, pinned)     # only y: 1 crossing

    expected = 2.0 + passes * a                        # exact in float: halves only
    if y[0] != expected or y[n_sim - 1] != expected:
        print("FAIL: saxpy result is wrong")
        sys.exit(1)
    return s


def main() -> int:
    pcie = Link()
    print("saxpy, 1 pass, pinned memory: total time, transfer share, setup share (model, not measured)\n")

    # ---- the slide ----
    # same kernel, three sizes per array: 4 KiB, 1 MiB, 16 MiB
    for n in (1024, 262144, 4194304):
        s = timeline(pcie, n, 1, True)                 # 1 pass, pinned memory
        total = s.upload_ms + s.kernel_ms + s.download_ms
        transfer = (s.upload_ms + s.download_ms) / total
        setup = 3 * pcie.setup_us / 1e3 / total        # 3 crossings
        print(f"{n:8d} floats {total:7.3f} ms transfer {100 * transfer:3.0f}%  setup {100 * setup:3.0f}%")
    # small: setup dominates. large: bandwidth dominates. Never the kernel
    # ---- end of the slide ----

    # the CPU side of the smallest job: 1024 elements at a typical 1 ns per element is about 1 us
    tiny = timeline(pcie, 1024, 1, True)
    tiny_total_us = (tiny.upload_ms + tiny.kernel_ms + tiny.download_ms) * 1e3
    print(f"\n4 KiB: {tiny_total_us:.1f} us through the GPU against about 1 us on the CPU: "
          "offloading tiny work is a loss")
    print("bigger batches amortize the setup, they do not fix a kernel that does little work per byte")
    return 0


if __name__ == "__main__":
    sys.exit(main())
