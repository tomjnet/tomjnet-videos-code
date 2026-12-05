#!/usr/bin/env bash
# Regenerates the listing of slide 3 (03_index.asm) from 03_index.cpp with your own compiler.
# Look at: at_vec is two mov and a ret, at_ptr is one mov and a ret. No call, no loop, no bounds check.
set -eu

# the compiler's own Assembly in Intel syntax (search the output for at_vec and at_ptr)
g++ -O2 -std=c++20 -S -masm=intel 03_index.cpp -o -

# the same two functions read back from the binary, with the C++ names demangled
g++ -O2 -std=c++20 03_index.cpp -o 03_index
objdump -d -M intel -C 03_index
