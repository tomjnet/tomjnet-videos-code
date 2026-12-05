#!/usr/bin/env bash
# Look at: the p50 and p99 of the three strategies next to their CPU time, then the context switch count.
# Run it on real Linux hardware: perf needs the counters and cpuidle needs a real core (WSL has neither).
set -eu

# build and run the three strategies
g++ -std=c++20 -O2 -pthread 08_measure.cpp -o measure
./measure
# typical shape, read your own numbers:
#   blocking  p50  50 us   p99 150 us   cpu  60 ms
#   spinning  p50 100 ns   p99   2 us   cpu 500 ms
#   hybrid    p50 150 ns   p99  80 us   cpu 120 ms
# two fixed cores, then count the context switches
taskset -c 2,3 ./measure
perf stat -e context-switches,cpu-migrations ./measure
# how long an idle core needs to leave each C-state, in us
grep . /sys/devices/system/cpu/cpu0/cpuidle/state*/latency
