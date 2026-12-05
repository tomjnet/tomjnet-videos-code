; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
_Z3sumPKii:                          ; sum(const int* p, int n), -O2
        test    esi, esi             ; n <= 0 ?
        jle     .L7                  ; then skip the loop
        movsx   rsi, esi             ; n as a 64 bit number
        xor     eax, eax             ; total = 0
        lea     rdx, [rdi+rsi*4]     ; rdx = p + n: the end pointer
.L6:
        add     eax, DWORD PTR [rdi] ; total += *p: one load, one add
        add     rdi, 4               ; ++p: one int is 4 bytes
        cmp     rdi, rdx             ; reached the end?
        jne     .L6                  ; no: jump back, this is the loop
        ret
.L7:    xor     eax, eax             ; empty array: return 0
        ret
