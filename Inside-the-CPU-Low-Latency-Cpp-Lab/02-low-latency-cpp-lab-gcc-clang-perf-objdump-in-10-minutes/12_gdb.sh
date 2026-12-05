#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 12: gdb, a first session
# Look at: where the breakpoint stops (sum, or main when sum was inlined), the arrow
# at the next instruction in the listing, and the registers rip, rdi and rsi.
set -eu
cd "$(dirname "$0")"
# the slides call the source sum.cpp and build next to it: do that in a scratch
# folder, so this folder keeps only sources
work="${TMPDIR:-/tmp}/low-latency-lab-02"
mkdir -p "$work"
cp 06_sum_array.cpp "$work/sum.cpp"
cd "$work"
[ -x sum_gcc ] || g++ -std=c++20 -O2 -Wall -Wextra -g sum.cpp -o sum_gcc

# one scripted session: stop in sum(), look around, leave
gdb -q -batch ./sum_gcc \
    -ex "set disassembly-flavor intel" \
    -ex "break sum" \
    -ex "run" \
    -ex "backtrace" \
    -ex "disassemble" \
    -ex "info registers rip rdi rsi"

# interactive: gdb -q ./sum_gcc, type the same commands,
# then stepi (one instruction), continue, quit
