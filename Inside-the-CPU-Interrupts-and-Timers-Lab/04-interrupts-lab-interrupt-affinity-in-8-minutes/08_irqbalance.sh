#!/usr/bin/env bash
# Interrupt Affinity in 8 Minutes - slide 8: irqbalance and managed irqs
# Look at: whether irqbalance is active, and the Input/output error of the last write,
# which is how a managed IRQ says no. Replace 45 with an NVMe queue IRQ of your machine.
set -eu

# irqbalance rewrites affinities every 10 seconds: is it running?
systemctl is-active irqbalance
# option 1: keep it away from the application CPUs 2 and 3
#   /etc/default/irqbalance:  IRQBALANCE_BANNED_CPULIST=2-3
sudo systemctl restart irqbalance
# option 2: stop it and place every IRQ by hand
sudo systemctl stop irqbalance
# mask for IRQs created later (3 = CPU 0 and CPU 1)
echo 3 | sudo tee /proc/irq/default_smp_affinity
# a managed IRQ (an NVMe queue) refuses the write, typical:
echo 1 | sudo tee /proc/irq/45/smp_affinity_list
#   tee: /proc/irq/45/smp_affinity_list: Input/output error
