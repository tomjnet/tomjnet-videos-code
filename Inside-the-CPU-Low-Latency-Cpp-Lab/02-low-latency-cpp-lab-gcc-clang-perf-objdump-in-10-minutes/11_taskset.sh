#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 11: taskset, pin the run to one core
# Look at: the affinity mask of the shell, then the same run pinned to core 2
# (needs at least 3 cores; pick another number if yours has fewer).
set -eu
cd "$(dirname "$0")"
# the slides call the source sum.cpp and build next to it: do that in a scratch
# folder, so this folder keeps only sources
work="${TMPDIR:-/tmp}/low-latency-lab-02"
mkdir -p "$work"
cp 06_sum_array.cpp "$work/sum.cpp"
cd "$work"
[ -x sum_gcc ] || g++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_gcc

# how many cores, and where may this shell run
nproc
taskset -p $$

# pin the run to core 2: no migration, warm caches
taskset -c 2 ./sum_gcc

# pin and count: the pair every later episode uses
taskset -c 2 perf stat -e cycles,instructions ./sum_gcc
