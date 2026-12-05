#!/usr/bin/env bash
# Builds the same source at three optimization levels and runs the three binaries on core 2.
# Look at the min and median lines: -O0 is typically several times slower than -O2; -O3 may or may not beat -O2.
set -eu

# same source, three optimization levels
g++ -std=c++20 -O0 07_bench_repeat.cpp -o 10_bench_O0
g++ -std=c++20 -O2 07_bench_repeat.cpp -o 10_bench_O2
g++ -std=c++20 -O3 07_bench_repeat.cpp -o 10_bench_O3
# same machine, same core, one after the other
for b in 10_bench_O0 10_bench_O2 10_bench_O3; do
    echo "== $b"
    taskset -c 2 ./$b
done
