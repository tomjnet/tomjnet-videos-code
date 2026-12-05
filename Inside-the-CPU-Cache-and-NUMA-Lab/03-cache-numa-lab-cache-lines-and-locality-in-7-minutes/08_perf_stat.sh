#!/usr/bin/env bash
# Look at: the two runs execute about the same instructions, but the column walk burns several times
# the cycles and reports about one cache miss per element. Build first (make), run on real Linux hardware.
set -eu

# cycles and cache misses of each traversal, on real Linux hardware
perf stat -e cycles,instructions,cache-misses ./04_rows_cols rows
perf stat -e cycles,instructions,cache-misses ./04_rows_cols cols
#   typical shape: the same instructions, several times the cycles
#   rows: few cache-misses, a low count of cycles per element
#   cols: about one miss per element, the core waits for RAM

# the cache line size of this machine, in bytes
getconf LEVEL1_DCACHE_LINESIZE
cat /sys/devices/system/cpu/cpu0/cache/index0/coherency_line_size
#   64
