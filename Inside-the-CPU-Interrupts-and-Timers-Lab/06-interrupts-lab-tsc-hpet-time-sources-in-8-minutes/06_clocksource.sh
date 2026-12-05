#!/usr/bin/env bash
# TSC, HPET and Hardware Time Sources in 8 Minutes - slide 6: the kernel's choice and the watchdog
# Look at current_clocksource: tsc (or kvm-clock, hyperv_clocksource_tsc_page in a VM) is the fast path;
# hpet or acpi_pm means every timestamp is a system call. dmesg needs root on most distributions.
set -eu

# which counter does the kernel read for every timestamp?
cd /sys/devices/system/clocksource/clocksource0
cat current_clocksource
#   tsc                       typical on bare metal
cat available_clocksource
#   tsc hpet acpi_pm          typical, best first
# did the watchdog ever demote the TSC?
sudo dmesg | grep -i -E 'clocksource|tsc' \
  || echo "(no clocksource lines left in the kernel log)"
#   clocksource: Switched to clocksource tsc          healthy
#   tsc: Marking TSC unstable due to clocksource watchdog
#   clocksource: Switched to clocksource hpet         slow path
