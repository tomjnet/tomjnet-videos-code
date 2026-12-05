#!/usr/bin/env bash
# Slide 2: two commands, one question. Look at: the label _Z3addii in main.s and the same
# instructions under "<_Z3addii>:" in the objdump output (Intel syntax, destination first).
set -eu
cd "$(dirname "$0")"

# the slide says main.cpp and program: here main.cpp is a copy of 05_add.cpp, removed at the end
cp 05_add.cpp main.cpp
trap 'rm -f main.cpp main.s program' EXIT

# 1. ask the compiler for Assembly instead of a program
g++ -O3 -S -masm=intel main.cpp -o main.s
head -40 main.s

# 2. or disassemble the program you already built
g++ -O3 main.cpp -o program
objdump -d -M intel program | head -60

# 3. the same thing in a browser: Compiler Explorer, godbolt.org
