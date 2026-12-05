#!/usr/bin/env bash
# Look at two lines of each perf report: "branches" is almost the same in both runs,
# "branch-misses" is tiny for the sorted run and many times larger for the shuffled one.
set -eu

# build the experiment of slide 7 with the normal flags
g++ -std=c++20 -O2 07_real_branch.cpp -o real_branch

# same program, one order per run, pinned to one core
taskset -c 2 perf stat -e branches,branch-misses ./real_branch sorted
taskset -c 2 perf stat -e branches,branch-misses ./real_branch shuffled

# read two lines: branches is almost the same in both runs,
# branch-misses is tiny when sorted and many times larger shuffled
