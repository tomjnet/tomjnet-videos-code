#!/usr/bin/env bash
# NUMA Topology and Memory Placement in 9 Minutes - slide 3: read the topology: lscpu and numactl
# Look at the number of NUMA nodes, the CPU list of each node and the distance table (10 is local).
# WSL, laptops and most virtual machines show one node; numactl comes from: sudo apt install numactl
set -eu

# sockets, NUMA nodes and the CPUs of every node
lscpu | grep -E 'Socket|NUMA'
#   Socket(s):            2          (typical two socket server)
#   NUMA node(s):         2
#   NUMA node0 CPU(s):    0-15,32-47
#   NUMA node1 CPU(s):    16-31,48-63

# memory per node and the distance table
numactl --hardware
#   node 0 size: 128000 MB     node 1 size: 128000 MB
#   node distances:   0: 10 21     1: 21 10
