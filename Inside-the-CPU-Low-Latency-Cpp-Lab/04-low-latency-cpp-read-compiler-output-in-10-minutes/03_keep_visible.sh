#!/usr/bin/env bash
# Slide 3: keep the function visible. Look at: the mangled label _Z3addii, its readable
# name from c++filt, and the demangled "<add(int, int)>:" header that objdump -C prints.
set -eu
cd "$(dirname "$0")"

# the slide says main.cpp and program: here main.cpp is a copy of 05_add.cpp, removed at the end
cp 05_add.cpp main.cpp
trap 'rm -f main.cpp main.s program' EXIT
g++ -O2 -fno-inline main.cpp -o program

# keep small functions in the output while you learn
g++ -O2 -fno-inline -S -masm=intel main.cpp -o main.s

# C++ mangles names: add(int, int) becomes _Z3addii
grep -n "^_Z" main.s
echo _Z3addii | c++filt

# or let objdump demangle every name: -C
objdump -d -M intel -C program | grep -A3 "add(int, int)>:"
