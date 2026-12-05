#!/usr/bin/env python3
"""PCIe and the GPU Boundary in 7 Minutes - slide 5: upload, kernel, download (Python version of 05_timeline.cpp)

Run: python3 05_timeline.py

The end to end timeline of one job on a discrete GPU: two uploads, the kernel, one download. The kernel
really runs in the simulator from episode 2 (the counters come from it); the times come from the link
model of slide 4 and from two device parameters. Typical orders of magnitude, not measurements.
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


def main() -> int:
    n = 4194304                                        # floats per array: 16 MiB
    n_bytes = float(n * SIZEOF_FLOAT)
    a = 0.5
    n_sim = simulated_threads(n)                       # the simulator runs 8192 threads, see SIM_THREADS
    x = [1.0] * n_sim                                  # doubles in Python; 1, 2 and 2.5 stay exact
    y = [2.0] * n_sim
    pcie = Link()

    # ---- the slide ----
    # saxpy for the simulator from episode 2: one multiply, one add
    def saxpy(tid: int, c: Counters) -> None:
        y[tid] = a * x[tid] + y[tid]

    s = Stages()                                       # all in milliseconds
    s.upload_ms = 2 * copy_ms(pcie, n_bytes, True)     # x and y: 2 crossings
    sim = Counters()
    run_block(saxpy, n_sim, sim)
    c = scaled(sim, n // n_sim)                        # c.steps: warps issued, for all n threads
    s.kernel_ms = LAUNCH_US / 1e3 + c.steps * STEP_NS / 1e6
    s.download_ms = copy_ms(pcie, n_bytes, True)       # only y: 1 crossing
    # ---- end of the slide ----

    total = s.upload_ms + s.kernel_ms + s.download_ms
    print(f"saxpy on {n} floats per array ({n_bytes / 1048576.0:.0f} MiB), pinned memory, "
          f"typical link, not measured\n")
    print(f"  c.steps = {c.steps} warps issued, c.idle_lane_steps = {c.idle_lane_steps}\n")
    print(f"  {'stage':<12} {'ms':>9} {'share':>7}")
    print(f"  {'upload x, y':<12} {s.upload_ms:9.3f} {100 * s.upload_ms / total:6.0f}%")
    print(f"  {'kernel':<12} {s.kernel_ms:9.3f} {100 * s.kernel_ms / total:6.0f}%")
    print(f"  {'download y':<12} {s.download_ms:9.3f} {100 * s.download_ms / total:6.0f}%")
    print(f"  {'total':<12} {total:9.3f}\n")

    # the picture of the slide, 60 columns wide: U upload, K kernel, D download
    width = 60
    u_cols = int(width * s.upload_ms / total + 0.5)
    k_cols = max(int(width * s.kernel_ms / total + 0.5), 1)
    pcie_row = "".join("U" if i < u_cols else ("." if i < u_cols + k_cols else "D") for i in range(width))
    sms_row = "".join("K" if u_cols <= i < u_cols + k_cols else "." for i in range(width))
    print(f"  PCIe |{pcie_row}|")
    print(f"  SMs  |{sms_row}|\n")
    print(f"the transfers are {100 * (s.upload_ms + s.download_ms) / total:.0f}% of the total: "
          "the GPU waits, works briefly, waits again")

    # correctness: the kernel really ran on every simulated thread
    expected = 2.0 + a * 1.0
    if y[0] != expected or y[n_sim - 1] != expected:
        print("FAIL: saxpy result is wrong")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
