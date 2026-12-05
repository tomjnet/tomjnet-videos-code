#!/usr/bin/env bash
# NUMA Topology and Memory Placement in 9 Minutes - slide 9: bind with numactl
# Compare the times per half that the two runs print: the second run reads every page across the link.
# Needs two NUMA nodes (on one node the --membind=1 line fails and the script stops); first: make 07_first_touch_main
set -eu

# threads and memory on node 0: every access is local
numactl --cpunodebind=0 --membind=0 ./07_first_touch_main

# threads on node 0, memory forced to node 1: all remote
numactl --cpunodebind=0 --membind=1 ./07_first_touch_main
#   typical: the remote run takes 1.3 to 2 times longer

# per node counters: other_node grows when pages go remote
numastat
#   numa_hit     812345   790112        (typical, two nodes)
#   other_node     1204    98456
