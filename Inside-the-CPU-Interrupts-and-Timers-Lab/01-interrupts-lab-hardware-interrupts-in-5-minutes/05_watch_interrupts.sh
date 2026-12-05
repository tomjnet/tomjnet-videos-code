#!/usr/bin/env bash
# Hardware Interrupts in 5 Minutes: From Device to Handler - slide 5: interrupt storms, and how to watch IRQs
# Look at: which rows of /proc/interrupts grow while the ping and the dd run, and in which CPU column.
# Run the watch in one terminal and the traffic lines in a second one. WSL shows almost no real devices.
set -eu

# one row per IRQ, one counter column per CPU (typical lines)
cat /proc/interrupts
#            CPU0     CPU1
#    43:   120355        0  PCI-MSI 524288-edge   nvme0q1
#    57:     8812   301477  PCI-MSI 1048576-edge  eth0-rx-0
#   LOC:   914022   887310  Local timer interrupts
# refresh every second, highlight the counters that moved
watch -n1 -d cat /proc/interrupts
# second terminal: network traffic, then storage traffic
ping -c 20 "$(ip route | awk '/default/ {print $3}')"
dd if=/dev/zero of=/tmp/irq.bin bs=1M count=256 conv=fsync
rm /tmp/irq.bin
