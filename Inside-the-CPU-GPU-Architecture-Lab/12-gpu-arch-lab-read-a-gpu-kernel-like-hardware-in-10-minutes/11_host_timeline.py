#!/usr/bin/env python3
"""Read a GPU Kernel Like Hardware in 10 Minutes - slide 11: question 6: host transfers (Python version of 11_host_timeline.cpp)

Run: python3 11_host_timeline.py

The end to end timeline of the sum on a discrete GPU: upload over PCIe, kernel, download. Every rate
is a typical order of magnitude, not a measurement: change them to the numbers of your own machine.
"""
import sys


def seconds(n_bytes: float, gb_per_s: float, latency_s: float) -> float:
    return latency_s + n_bytes / (gb_per_s * 1e9)


def main() -> int:
    print("floats        upload ms  kernel ms  download ms  GPU total ms  CPU in place ms  upload share")
    transfer_dominates = False
    for n in (1e4, 1e6, 1e8):
        # model numbers, typical, not measured: latency + bytes / rate
        n_bytes = 4.0 * n                                   # n floats to sum
        up = seconds(n_bytes, 25.0, 10e-6)                  # PCIe 4.0 x16 upload
        kernel = seconds(2.0 * n_bytes, 500.0, 5e-6)        # VRAM bound
        down = seconds(4.0, 25.0, 10e-6)                    # one float back
        cpu = seconds(n_bytes, 30.0, 0.0)                   # host RAM, no PCIe
        # the sum alone never pays for the upload: keep the data on the GPU

        total = up + kernel + down
        print(f"  {n:10.0f}  {up * 1e3:9.3f}  {kernel * 1e3:9.3f}  {down * 1e3:11.3f}  "
              f"{total * 1e3:12.3f}  {cpu * 1e3:15.3f}  {100.0 * up / total:10.1f}%")
        transfer_dominates = up > kernel and total > cpu    # the last, largest input decides, as in the C++
    print("\nsmall inputs pay the fixed latencies, large inputs pay the bus: either way the upload is the bill")
    print("when the data already lives in VRAM only the kernel column remains")
    return 0 if transfer_dominates else 1


if __name__ == "__main__":
    sys.exit(main())
