#!/usr/bin/env bash
# SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 9: what does your nic offload today?
# Look at: the hw-tc-offload line ([fixed] means the card has no programmable tables) and whether tc marks
# a rule in_hw or not_in_hw. Needs real Linux hardware (sudo apt install pciutils ethtool iproute2) and the
# name of your interface instead of eth0 (ip link lists them); inside WSL lspci shows no network card.
set -eu

# which network cards are on the PCIe bus (none inside WSL)
lspci | grep -i ethernet

# what the card already offloads; typical lines:
ethtool -k eth0
#   rx-checksumming: on
#   tcp-segmentation-offload: on
#   hw-tc-offload: off [fixed]

# a SmartNIC takes tc flower rules in hardware; a plain NIC refuses
sudo ethtool -K eth0 hw-tc-offload on
tc -s filter show dev eth0 ingress
