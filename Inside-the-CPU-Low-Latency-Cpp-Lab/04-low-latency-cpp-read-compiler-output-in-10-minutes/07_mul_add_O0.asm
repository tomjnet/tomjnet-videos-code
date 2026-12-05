; typical g++ -O0 -S -masm=intel output, trimmed; yours may differ
; g++ -S writes the operand as DWORD PTR -4[rbp]; objdump and Compiler Explorer write [rbp-4]: same thing
; int mul_add(int a, int b, int c) { return a * b + c; }   at -O0
_Z7mul_addiii:
        push    rbp                     ; save the caller's frame
        mov     rbp, rsp                ; open our stack frame
        mov     DWORD PTR [rbp-4], edi  ; a: register to memory
        mov     DWORD PTR [rbp-8], esi  ; b: register to memory
        mov     DWORD PTR [rbp-12], edx ; c: register to memory
        mov     eax, DWORD PTR [rbp-4]  ; load a back
        imul    eax, DWORD PTR [rbp-8]  ; eax = a * b, b from memory
        mov     edx, eax                ; park the product in edx
        mov     eax, DWORD PTR [rbp-12] ; load c back
        add     eax, edx                ; eax = c + a * b
        pop     rbp                     ; close the frame
        ret
