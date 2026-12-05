; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; static int square(int x) { return x * x; }
; int sum_sq(int a, int b) { return square(a) + square(b); }

_Z6sum_sqii:                     ; -O2: where is square()?
        imul    edi, edi         ; a * a: square(a), inlined
        imul    esi, esi         ; b * b: square(b), inlined
        lea     eax, [rdi+rsi]   ; add the two squares
        ret                      ; no call, no _ZL6squarei label
