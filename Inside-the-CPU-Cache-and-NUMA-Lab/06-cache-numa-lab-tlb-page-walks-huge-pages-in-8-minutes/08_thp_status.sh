#!/usr/bin/env bash
# TLBs, Page Walks and Huge Pages in 8 Minutes - slide 8: check the kernel: /proc/meminfo and the THP switch
# Look at AnonHugePages (transparent huge pages in use now) and at the word in brackets of the THP switch.
# The last command needs perf, real Linux hardware and a built sample (make 07_madvise_huge): WSL has no counters.
set -eu

# huge pages the kernel has handed out (typical output)
grep -i huge /proc/meminfo
#   AnonHugePages:    262144 kB
#   HugePages_Total:       0
#   Hugepagesize:       2048 kB
# the THP switch: always, madvise or never, brackets mark the choice
cat /sys/kernel/mm/transparent_hugepage/enabled
#   always [madvise] never
# count TLB misses: real hardware only, a VM or WSL hides the counter
perf stat -e dTLB-load-misses ./07_madvise_huge
