#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 7: compile it twice, g++ and clang++
# Look at: both binaries print the same total. The binaries land in a scratch folder,
# the other scripts of this folder reuse them.
set -eu
cd "$(dirname "$0")"
# the slides call the source sum.cpp and build next to it: do that in a scratch
# folder, so this folder keeps only sources
work="${TMPDIR:-/tmp}/low-latency-lab-02"
mkdir -p "$work"
cp 06_sum_array.cpp "$work/sum.cpp"
cd "$work"

# same source, two compilers, the normal build of this series
g++     -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_gcc
clang++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_clang

# both must print the same total
./sum_gcc
./sum_clang

# -O2: optimized, like production
# -g: symbols for gdb and objdump, the machine code is the same
# -march=native: not yet, a later episode says why
