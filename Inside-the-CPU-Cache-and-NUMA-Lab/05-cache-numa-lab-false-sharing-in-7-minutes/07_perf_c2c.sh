#!/usr/bin/env bash
# False Sharing in 7 Minutes - slide 7: find it with perf c2c.
# Look at the HITM column: one hot cache line, two offsets (0x0 and 0x8), two threads.
# Needs real Linux hardware and the linux-tools package; a virtual machine or WSL hides the counters.
set -eu

# Build with symbols so perf can name the struct and its fields.
g++ -std=c++20 -O2 -g -pthread 04_two_threads.cpp -o two_threads
# Record cache to cache traffic, then list the hottest lines.
sudo perf c2c record ./two_threads
sudo perf c2c report --stdio
# Typical report: one line, two offsets, two threads, many HITM.
#   Cacheline 0x55d0c0a040  HITM 48.9%  offset 0x0  tid 4101
#   Cacheline 0x55d0c0a040  HITM 51.1%  offset 0x8  tid 4102
# Cheap first check: cache misses of the run.
perf stat -e cache-misses ./two_threads
