#!/usr/bin/env bash
# Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 10: cyclictest and the irq affinity change
# Look at Max in the two cyclictest summaries: Min and Avg stay, Max is what the IRQ move changes.
# Needs root, the rt-tests package (sudo apt install rt-tests) and real hardware: WSL has no IRQs to move.
# IRQ 45 and CPU 3 are examples: pick an IRQ that counts up on the CPU you measure.
set -eu

# reference tool: 1 thread on CPU 3, priority 95, 1000 us interval
sudo cyclictest -m -p95 -a3 -t1 -i1000 -l100000 -h400 -q
#   typical: T: 0 Min: 2 Avg: 5 Max: 312   (microseconds)
# before: which IRQs count up on CPU 3
grep -E 'CPU3|nvme|eth' /proc/interrupts | head -5
# the one change: move IRQ 45 to the housekeeping CPUs 0-1
echo 0-1 | sudo tee /proc/irq/45/smp_affinity_list
# after: same command, same duration, compare the histograms
sudo cyclictest -m -p95 -a3 -t1 -i1000 -l100000 -h400 -q
#   typical: T: 0 Min: 2 Avg: 5 Max: 41    (same average)
