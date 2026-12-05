; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; int add(int a, int b) { return a + b; }
; g++ -O2 -S -masm=intel, trimmed to the function

_Z3addii:                        ; add(int, int), mangled
        lea     eax, [rdi+rsi]   ; eax = a + b: a in edi, b in esi
        ret                      ; the caller reads the result in eax
