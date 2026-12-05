#!/usr/bin/env bash
# Interrupt Affinity in 8 Minutes - slide 6: move an irq and watch the counter
# Look at: the effective list before and after the write, then the CPU2 column of the
# eth0 line, the only one that keeps growing. Replace eth0 and 27 with your NIC and IRQ.
set -eu

# pick an IRQ you can trigger: a NIC receive queue (typical line)
grep eth0 /proc/interrupts
#   27:   90210       0       0       0  PCI-MSI  eth0-rx-0
# where may it run, and where does it really land?
cat /proc/irq/27/smp_affinity_list
cat /proc/irq/27/effective_affinity_list
# root only: move it to CPU 2, as a list or as a hex mask (4 = bit 2)
echo 2 | sudo tee /proc/irq/27/smp_affinity_list
echo 4 | sudo tee /proc/irq/27/smp_affinity
# make traffic, then watch the CPU2 column grow
watch -n1 'grep eth0 /proc/interrupts'
