#!/usr/bin/env bash
# Interrupt Affinity in 8 Minutes - slide 9: keep the irq on the numa node of the device
# Look at: the node number of the NIC and the CPU list of that node; the IRQ list you
# write in 06_move_irq.sh should come from that CPU list. WSL shows a single node.
set -eu

# which NUMA node is the NIC wired to? (-1 = a single node)
cat /sys/class/net/eth0/device/numa_node
# the CPUs of that node: choose the IRQ list from here
cat /sys/devices/system/node/node0/cpulist
#   0-7,16-23        (typical, two socket machine)
# the hint of the kernel for this IRQ
cat /proc/irq/27/node
