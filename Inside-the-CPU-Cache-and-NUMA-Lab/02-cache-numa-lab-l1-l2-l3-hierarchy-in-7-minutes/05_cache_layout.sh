#!/usr/bin/env bash
# L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 5: read your cache layout
# Look at WAYS and SETS in each row and check that ONE-SIZE = ways x sets x line size, then at
# shared_cpu_list: one core (and its hyperthread sibling) for L1 and L2, every core of the socket for L3.
# In WSL or a virtual machine you see whatever the hypervisor reports.
set -eu

# one row per cache: size, ways, type, level, sets, line size
lscpu -C
#   NAME ONE-SIZE ALL-SIZE WAYS TYPE        LEVEL  SETS COHERENCY-SIZE
#   L1d       48K     384K   12 Data            1    64             64
#   L1i       32K     256K    8 Instruction     1    64             64
#   L2         1M       8M   16 Unified         2  1024             64
#   L3        16M      16M   16 Unified         3 16384             64
# typical and trimmed, yours will differ; the same facts live in sysfs
cd /sys/devices/system/cpu/cpu0/cache
grep . index*/level index*/type index*/size index*/shared_cpu_list
