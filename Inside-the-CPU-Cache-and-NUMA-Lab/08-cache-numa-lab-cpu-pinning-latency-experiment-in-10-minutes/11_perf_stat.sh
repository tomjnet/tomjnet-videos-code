#!/usr/bin/env bash
# CPU Pinning and a Complete Latency Experiment - slide 11: perf stat: cycles, cache-misses, migrations
# Compare the migrations line of the first run with the second one: pinned from outside it drops to 0 or 1.
# Needs perf and real hardware (a virtual machine or WSL reports the hardware counters as not supported); first: make 06_measure
set -eu

# Count hardware and scheduler events around the unpinned run.
perf stat -e cycles,cache-misses,migrations ./06_measure
#   typical lines (yours will differ):
#     1,204,551,310   cycles
#         6,220,114   cache-misses
#                37   migrations
# Same binary, pinned from outside: migrations drop to 0 or 1.
perf stat -e cycles,cache-misses,migrations taskset -c 2 ./06_measure
# One run is an anecdote: repeat five times, perf prints the spread.
perf stat -r 5 -e cycles,migrations taskset -c 2 ./06_measure
