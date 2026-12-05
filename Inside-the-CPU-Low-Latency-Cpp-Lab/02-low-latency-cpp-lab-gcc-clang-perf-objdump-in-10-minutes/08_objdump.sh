#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 8: objdump, read the machine code
# Look at: the loop of sum(): a load from [rdi], an add, a compare and a jump back.
# Compare the g++ listing with the clang++ one (xmm registers mean a vectorized loop).
set -eu
cd "$(dirname "$0")"
# the slides call the source sum.cpp and build next to it: do that in a scratch
# folder, so this folder keeps only sources
work="${TMPDIR:-/tmp}/low-latency-lab-02"
mkdir -p "$work"
cp 06_sum_array.cpp "$work/sum.cpp"
cd "$work"
[ -x sum_gcc ] || g++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_gcc
[ -x sum_clang ] || clang++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_clang

# -d: disassemble the code  -M intel: Intel syntax
# -C: readable C++ names instead of mangled ones
objdump -d -M intel -C sum_gcc | less

# only our function: from its label to the next empty line
objdump -d -M intel -C sum_gcc | awk '/^[0-9a-f]+ <sum\(/,/^$/'
objdump -d -M intel -C sum_clang | awk '/^[0-9a-f]+ <sum\(/,/^$/'

# look for: the load from [rdi], the add, the compare and jump
# clang often vectorizes this loop at -O2: xmm registers, paddq
