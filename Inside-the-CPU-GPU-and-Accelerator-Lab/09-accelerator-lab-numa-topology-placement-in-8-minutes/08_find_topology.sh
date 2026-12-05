#!/usr/bin/env bash
# Look at: the NUMA node that owns the PCIe device, the CPUs of that node, and the device pairs that
# nvidia-smi marks SYS (across the socket link). Put your own PCI address (lspci -D) and node number in.
set -eu

# the whole machine as a tree: sockets, caches, PCIe devices
lstopo --of console
# which NUMA node owns this PCIe device (-1: no NUMA information)
cat /sys/bus/pci/devices/0000:41:00.0/numa_node
#   1                                                  (typical)
# the CPUs of that node: pin the threads of the device here
cat /sys/devices/system/node/node1/cpulist
#   16-31,48-63                                        (typical)
# GPU to GPU and GPU to NIC paths, from best to worst
nvidia-smi topo -m
#   PIX one switch, PHB host bridge, SYS across sockets (typical)
