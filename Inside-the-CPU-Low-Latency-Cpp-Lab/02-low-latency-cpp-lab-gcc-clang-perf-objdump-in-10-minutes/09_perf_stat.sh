#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 9: perf stat, ask the CPU
# Look at: cycles, instructions, the 'insn per cycle' ratio, branch-misses, cache-misses.
# 'not supported' next to a counter means a virtual machine or WSL. Needs sudo once.
set -eu
cd "$(dirname "$0")"
# the slides call the source sum.cpp and build next to it: do that in a scratch
# folder, so this folder keeps only sources
work="${TMPDIR:-/tmp}/low-latency-lab-02"
mkdir -p "$work"
cp 06_sum_array.cpp "$work/sum.cpp"
cd "$work"
[ -x sum_gcc ] || g++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_gcc

# may a normal user read the counters? Ubuntu ships 4: no
cat /proc/sys/kernel/perf_event_paranoid

# 1 allows it for your own programs, until the next reboot
sudo sysctl kernel.perf_event_paranoid=1

# count hardware events while the program runs
perf stat -e cycles,instructions,branch-misses,cache-misses \
    ./sum_gcc

# "not supported" next to a counter: this is a VM or WSL
