#!/usr/bin/env bash
# Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 3: install the tools
# Look at: every package installs without an error. On WSL the last package does not
# exist (Microsoft ships its own kernel): perf belongs on real Linux hardware.
set -eu

# Ubuntu 24.04: compilers, debugger, binutils (objdump), make
sudo apt update
sudo apt install -y build-essential clang gdb binutils make

# perf lives in linux-tools and must match the running kernel
sudo apt install -y linux-tools-common linux-tools-generic \
    linux-tools-$(uname -r)

# taskset is part of util-linux: already installed
