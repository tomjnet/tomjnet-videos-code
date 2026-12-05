#!/usr/bin/env python3
"""PCIe and the GPU Boundary in 7 Minutes - slide 4: the link as a model (Python version of 04_link_model.cpp)

Run: python3 04_link_model.py

A model, not a driver: one PCIe crossing costs a fixed setup plus bytes over bandwidth, and a pageable
buffer pays one more pass over the data (the staging copy). Every number is a typical order of
magnitude, not a measurement: change the three parameters and read the table again.
"""
import sys
from dataclasses import dataclass


# ---- the slide ----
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
# ---- end of the slide ----


def main() -> int:
    pcie = Link()
    print(f"link model: setup {pcie.setup_us:.0f} us, {pcie.gb_per_s:.0f} GB/s, "
          f"staging copy {pcie.staging_gb_per_s:.0f} GB/s (typical, not measured)\n")
    print(f"{'bytes':>12} {'pinned ms':>12} {'pageable ms':>14} {'ratio':>10} {'setup share':>12}")

    sizes = [4096.0, 65536.0, 1048576.0, 16777216.0, 268435456.0]
    for n_bytes in sizes:
        pinned = copy_ms(pcie, n_bytes, True)
        pageable = copy_ms(pcie, n_bytes, False)
        setup_share = pcie.setup_us / 1e3 / pinned           # the constant against the slope
        print(f"{n_bytes:12.0f} {pinned:12.4f} {pageable:14.4f} {pageable / pinned:9.2f}x "
              f"{100 * setup_share:11.0f}%")

    # where the constant and the slope cost the same: below it a copy is latency, above it bandwidth
    break_even_bytes = pcie.setup_us / 1e6 * pcie.gb_per_s * 1e9
    print(f"\nsetup equals bytes over bandwidth at {break_even_bytes:.0f} bytes "
          f"(about {break_even_bytes / 1024.0:.0f} KiB)")
    print("small copies are all constant, large copies are all slope")
    return 0


if __name__ == "__main__":
    sys.exit(main())
