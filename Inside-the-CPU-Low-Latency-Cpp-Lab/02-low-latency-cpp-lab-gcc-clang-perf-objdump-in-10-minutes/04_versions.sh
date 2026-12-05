#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 4: check the versions
# Look at: the first line of each tool, and the CPU model, core count and cache sizes.
# Keep this output next to every timing you take later.
set -eu

# the compilers: write the versions down, listings change with them
g++ --version | head -n 1
clang++ --version | head -n 1

# the inspection tools
objdump --version | head -n 1
gdb --version | head -n 1
perf --version

# the machine: CPU model, core count, cache sizes
lscpu | grep -E 'Model name|^CPU\(s\)|L1d|L2|L3'
