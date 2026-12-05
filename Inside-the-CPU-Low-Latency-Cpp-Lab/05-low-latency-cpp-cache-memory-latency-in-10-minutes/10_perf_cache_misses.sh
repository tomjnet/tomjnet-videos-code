#!/usr/bin/env bash
# Look at: cache-misses, its share of cache-references and the seconds elapsed in the two reports. Row and col run
# the same additions and print the same sum; only the misses differ. Real Linux hardware: a VM hides the counters.
set -eu

# build the row versus column sample with the normal flags
g++ -std=c++20 -O2 05_row_vs_column.cpp -o 05_row_vs_column

# the two hardware counters we want, pinned to one core
EV=cache-misses,cache-references
taskset -c 2 perf stat -e $EV ./05_row_vs_column row
taskset -c 2 perf stat -e $EV ./05_row_vs_column col

# read: misses, misses per reference, seconds elapsed
# same instructions, same sum: only the misses change
