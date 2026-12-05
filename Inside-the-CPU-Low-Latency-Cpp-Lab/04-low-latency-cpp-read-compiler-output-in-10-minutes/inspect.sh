#!/usr/bin/env bash
# Regenerates every .asm listing of this folder with your own compiler. Look at: the same shapes as the
# slides (lea, stack traffic at -O0, cmp + backward jump, xmm, cmovge, no call); the exact text may differ.
set -eu
cd "$(dirname "$0")"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

# show <file.cpp> <optimization flag> <mangled symbol>: one function, from the compiler and from objdump
show() {
    echo
    echo "=== $1  $2  $(echo "$3" | c++filt)"
    echo "--- g++ $2 -S -masm=intel $1 -o -"
    g++ -std=c++20 "$2" -S -masm=intel "$1" -o - \
        | sed -n "/^$3:/,/cfi_endproc/p" | grep -vE '^[[:space:]]+\.(cfi|p2align|type|size|globl|section)'
    echo "--- objdump -d -M intel"
    g++ -std=c++20 "$2" -c "$1" -o "$tmp/unit.o"
    objdump -d -M intel --no-show-raw-insn "--disassemble=$3" "$tmp/unit.o" | grep -E '^[[:space:]]+[0-9a-f]+:'
}

show 05_add.cpp        -O2 _Z3addii
show 07_mul_add_O0.cpp -O0 _Z7mul_addiii
show 08_mul_add_O2.cpp -O2 _Z7mul_addiii
show 09_sum_loop.cpp   -O2 _Z3sumPKii
show 10_sum_simd.cpp   -O3 _Z3sumPKii
show 11_max_cmov.cpp   -O2 _Z6max_ofii
show 12_inline.cpp     -O2 _Z6sum_sqii
