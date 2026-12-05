#!/usr/bin/env bash
# Regenerates the listing of 03_branch.asm. Look for check(int), mangled as _Z5checki:
# one cmp, one conditional jump (jg or jle), then the call or the jump into on_big.
set -eu

# the compiler's own Assembly, Intel syntax, on the terminal
g++ -std=c++20 -O2 -S -masm=intel 03_branch.cpp -o -

# the same function from the object file, as the CPU will see it
g++ -std=c++20 -O2 -c 03_branch.cpp -o 03_branch.o
objdump -d -M intel 03_branch.o
