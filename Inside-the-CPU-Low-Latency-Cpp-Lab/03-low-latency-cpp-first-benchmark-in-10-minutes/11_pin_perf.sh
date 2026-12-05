#!/usr/bin/env bash
# Pins the benchmark to core 2 and cross checks the timer with the hardware counters (run 10_opt_levels.sh first).
# Look at instructions and "insn per cycle": -O0 runs many more instructions for the same work. Needs real Linux hardware.
set -eu

# pin the benchmark to one core: the scheduler cannot move it
taskset -c 2 ./10_bench_O2
# cross check the timer with the hardware counters
perf stat -e cycles,instructions,cache-misses,branch-misses \
    taskset -c 2 ./10_bench_O2
# compare with -O0: many more instructions for the same work
perf stat -e cycles,instructions taskset -c 2 ./10_bench_O0
