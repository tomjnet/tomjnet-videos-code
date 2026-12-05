#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 13: write anywhere, time on real hardware
# Look at: 'none' (real hardware), 'performance' (the governor) and a load average near zero.
# Anything else: fine for writing code, not for taking timings.
set -eu

# real hardware? "none" means no virtual machine
systemd-detect-virt || true          # exits 1 when the answer is none
# the frequency governor: performance, not powersave
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor \
    || echo "no cpufreq here: a virtual machine or WSL"
sudo cpupower frequency-set -g performance
# a quiet machine: load average near zero
uptime
