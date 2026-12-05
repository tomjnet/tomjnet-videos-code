#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 5: the project structure
# Look at: low-latency-cpp/ with one folder per episode, created under your home folder
# (or under the folder given as first argument). Safe to run twice.
set -eu
cd "${1:-$HOME}"

# one folder per episode, created once
mkdir -p low-latency-cpp && cd low-latency-cpp
mkdir -p 01-intro 02-setup 03-first-benchmark 04-assembly \
    05-cache 06-branching 07-data-structures 08-ring-buffer \
    09-summary

# today we work in 02-setup
cd 02-setup
pwd
