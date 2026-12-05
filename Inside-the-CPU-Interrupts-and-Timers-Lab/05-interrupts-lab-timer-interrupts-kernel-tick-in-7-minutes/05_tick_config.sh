#!/usr/bin/env bash
# Look at: CONFIG_HZ (the tick rate, 250 or 1000) and whether NO_HZ_IDLE and NO_HZ_FULL were compiled in,
# then which cores were booted with nohz_full= and the LOC row of /proc/interrupts growing every second.
set -eu

# On WSL there is no /boot/config: replace the two grep lines with
#   zcat /proc/config.gz | grep -E 'CONFIG_HZ|CONFIG_NO_HZ'
# getconf CLK_TCK prints 100 on every Linux: that is USER_HZ, not the tick.

# The tick rate this kernel was built with (typical: 250 or 1000)
grep 'CONFIG_HZ' /boot/config-$(uname -r)
#   CONFIG_HZ_250=y
#   CONFIG_HZ=250
# Tickless support: idle only, or full dynticks (typical)
grep 'CONFIG_NO_HZ' /boot/config-$(uname -r)
#   CONFIG_NO_HZ_IDLE=y
#   CONFIG_NO_HZ_FULL=y
# Cores booted with nohz_full=, usually none
cat /sys/devices/system/cpu/nohz_full
# The local timer row, refreshed every second
watch -n1 "grep -E 'CPU0|LOC' /proc/interrupts"
