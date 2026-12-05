; typical g++ -O2 -S -masm=intel output, trimmed; yours may differ
; int at_vec(const std::vector<int>& v, std::size_t i) { return v[i]; }
; g++ -O2 -S -masm=intel, trimmed: rdi = &v, rsi = i
at_vec:
    mov  rax, QWORD PTR [rdi]         ; load begin, the first pointer
    mov  eax, DWORD PTR [rax+rsi*4]   ; load begin[i]: base + i * 4
    ret                               ; O(1): no loop, no bounds check

; int at_ptr(const int* p, std::size_t i) { return p[i]; }
at_ptr:                               ; rdi = p, rsi = i
    mov  eax, DWORD PTR [rdi+rsi*4]   ; a raw array: one load
    ret                               ; the vector costs one more mov
