#!/usr/bin/env python3
"""PCIe and the GPU Boundary in 7 Minutes - slide 7: overlap copies with compute (Python version of 07_overlap.cpp)

Run: python3 07_overlap.py

One clock per engine: the upload copy engine, the SMs and the download copy engine. A chunk's stage starts
when its engine is free and its input has arrived, so three chunks can be in flight at once. No copy gets
faster: the slowest stage sets the pace. Typical orders of magnitude, not measurements.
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


# the loop of the slide as a function, for the second experiment
def overlapped_ms(s: Stages, chunks: int) -> float:
    up_free = gpu_free = down_free = 0.0
    for _ in range(chunks):
        up_free = up_free + s.upload_ms
        gpu_free = max(up_free, gpu_free) + s.kernel_ms
        down_free = max(gpu_free, down_free) + s.download_ms
    return down_free


def main() -> int:
    pcie = Link()
    chunks = 8
    chunk_floats = 524288                              # 2 MiB per array and per chunk
    s = timeline(pcie, chunk_floats, 1, True)          # async copies need pinned memory

    # ---- the slide ----
    # three engines at once: upload DMA, the SMs, download DMA
    up_free = gpu_free = down_free = 0.0               # ms, when each idles
    for _ in range(chunks):
        up_free = up_free + s.upload_ms                            # copy engine 1
        gpu_free = max(up_free, gpu_free) + s.kernel_ms            # needs data
        down_free = max(gpu_free, down_free) + s.download_ms
    serial_ms = chunks * (s.upload_ms + s.kernel_ms + s.download_ms)
    # down_free is the overlapped total: the slowest stage sets the pace
    # ---- end of the slide ----

    print(f"{chunks} chunks of 2 MiB per array, pinned memory (model, not measured)\n")
    print(f"per chunk: upload {s.upload_ms:.3f} ms, kernel {s.kernel_ms:.3f} ms, "
          f"download {s.download_ms:.3f} ms")
    print(f"  1 pass    serial {serial_ms:7.3f} ms   overlapped {down_free:7.3f} ms   "
          f"{serial_ms / down_free:.2f}x   (the upload sets the pace)")

    # a heavier kernel balances the stages, and the gain grows
    heavy = timeline(pcie, chunk_floats, 10, True)
    heavy_serial = chunks * (heavy.upload_ms + heavy.kernel_ms + heavy.download_ms)
    heavy_overlap = overlapped_ms(heavy, chunks)
    print(f" 10 passes  serial {heavy_serial:7.3f} ms   overlapped {heavy_overlap:7.3f} ms   "
          f"{heavy_serial / heavy_overlap:.2f}x   (the kernel sets the pace)")

    print("\nlatency hiding at the system level: no copy got faster, the engines stopped waiting")
    if down_free > serial_ms or overlapped_ms(s, chunks) != down_free:
        print("FAIL: the pipeline model is inconsistent")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
