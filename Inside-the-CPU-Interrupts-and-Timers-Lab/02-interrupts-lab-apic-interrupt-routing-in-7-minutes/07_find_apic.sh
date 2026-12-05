#!/usr/bin/env bash
# Look at: the apic and x2apic flags, the IOAPIC line of the kernel log (address and pin range), and the
# IO-APIC rows of /proc/interrupts with one counter column per CPU. WSL and virtual machines show few or none.
set -eu

# Does this CPU have a local APIC, and the x2APIC mode?
grep -m1 -o -w -e apic -e x2apic /proc/cpuinfo || echo "  (no apic flag reported here)"
#   apic
#   x2apic                                  (typical, yours may differ)
# What the kernel found at boot: the I/O APIC and its pins
sudo dmesg | grep -i apic | head -n 4 || echo "  (no APIC lines in the kernel log here)"
#   IOAPIC[0]: apic_id 2, version 32, address 0xfec00000, GSI 0-23
# Sources that still arrive through I/O APIC pins, one column per CPU
grep IO-APIC /proc/interrupts || echo "  (no IO-APIC rows: emulated hardware, try real Linux)"
#   1:    0    9    0    0  IO-APIC   1-edge   i8042
#   8:    0    0    1    0  IO-APIC   8-edge   rtc0
