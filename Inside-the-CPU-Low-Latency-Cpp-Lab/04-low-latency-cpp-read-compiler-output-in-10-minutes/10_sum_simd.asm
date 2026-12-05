; typical g++ -O3 -S -masm=intel output, trimmed; yours may differ
; the hot loop of sum() at -O3: four ints per step
.L7:
        movdqu  xmm2, XMMWORD PTR [rax] ; load p[i] to p[i+3] at once
        add     rax, 16                 ; advance 4 ints: 16 bytes
        paddd   xmm0, xmm2              ; four additions in one
        cmp     rax, rdx                ; reached the end?
        jne     .L7                     ; no: jump back
; with -march=native the registers may become ymm: eight ints
