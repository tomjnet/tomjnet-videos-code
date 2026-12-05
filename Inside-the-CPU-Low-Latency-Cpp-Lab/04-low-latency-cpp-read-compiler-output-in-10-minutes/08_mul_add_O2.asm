; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; int mul_add(int a, int b, int c) { return a * b + c; }   at -O2
; same source, same result, no stack traffic

_Z7mul_addiii:
        imul    edi, esi         ; edi = a * b, inside the register
        lea     eax, [rdi+rdx]   ; eax = a * b + c
        ret                      ; 3 instructions, 0 stores, 0 loads
