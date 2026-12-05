; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; int max_of(int a, int b) { return a > b ? a : b; }   at -O2

_Z6max_ofii:
        cmp     edi, esi         ; compare a with b: sets the flags
        mov     eax, esi         ; assume the answer is b
        cmovge  eax, edi         ; if a >= b, the answer is a
        ret                      ; no jump: nothing to mispredict
