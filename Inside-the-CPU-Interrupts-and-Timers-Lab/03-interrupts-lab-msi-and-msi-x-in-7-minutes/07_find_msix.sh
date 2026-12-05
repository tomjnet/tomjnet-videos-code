#!/usr/bin/env bash
# Look at: which capability says Enable+ (MSI-X wins when a device offers both) and its Count (the table size).
# Then, in /proc/interrupts: one line per vector, named after its queue, and whether the counts draw a diagonal.
# Needs real Linux hardware: WSL shows no real PCIe devices. lspci -vv needs root to print the capabilities.
set -eu

# which devices offer MSI or MSI-X, and which one is on (typical)
sudo lspci -vv | grep -i 'msi'
#   Capabilities: [50] MSI: Enable- Count=1/1 Maskable+ 64bit+
#   Capabilities: [70] MSI-X: Enable+ Count=64 Masked-

# one line per vector: match the queue names to the CPU columns
grep -E 'CPU|eth0|nvme' /proc/interrupts
#          CPU0   CPU1   CPU2   CPU3
#   98:    8120      0      0      0  IR-PCI-MSIX  eth0-TxRx-0
#   99:       0   7954      0      0  IR-PCI-MSIX  eth0-TxRx-1
#  100:       0      0   8233      0  IR-PCI-MSIX  eth0-TxRx-2
