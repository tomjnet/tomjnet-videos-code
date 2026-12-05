#!/usr/bin/env bash
# TSC, HPET and Hardware Time Sources in 8 Minutes - slide 3: the tsc: a counter inside every core
# Look for constant_tsc and nonstop_tsc once per logical CPU: together they are the invariant TSC.
# A virtual machine (WSL included) may hide some flags or add tsc_reliable; bare metal shows them all.
set -eu

# does this CPU have a TSC, and is it invariant?
grep -o -w -E 'tsc|constant_tsc|nonstop_tsc|rdtscp' /proc/cpuinfo \
  | sort | uniq -c
#   typical, 8 logical CPUs: every flag once per CPU
#       8 constant_tsc      same rate at every frequency
#       8 nonstop_tsc       keeps counting in deep sleep states
#       8 rdtscp            also returns the CPU number
#       8 tsc
# reading it is one instruction, about 20 to 30 cycles:
#   rdtsc                   ; EDX:EAX = 64 bit cycle counter
#   lfence ; rdtsc          ; fenced: wait for earlier instructions
