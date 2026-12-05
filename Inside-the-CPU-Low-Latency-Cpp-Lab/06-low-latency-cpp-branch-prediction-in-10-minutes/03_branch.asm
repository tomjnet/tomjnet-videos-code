; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; void check(int x) { if (x >= 128) on_big(x); }     g++ -O2
_Z5checki:                   ; check(int): x arrives in edi
        cmp     edi, 127     ; compare x with 127, set the flags
        jg      .L4          ; x > 127 is x >= 128: jump if so
        ret                  ; not taken: fall through, return
.L4:
        jmp     _Z6on_bigi   ; taken: tail call on_big(x)
; after jg there are two possible next instructions:
; the fetch stage must pick one before cmp has run
