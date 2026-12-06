bits 64
default rel

section .text
global dot_product_sse2:function

; System V AMD64: rdi = a, rsi = b, rdx = count; return double in xmm0.
; Only caller-saved registers are used. No alignment requirement on inputs.
dot_product_sse2:
    xorpd xmm0, xmm0
    cmp rdx, 2
    jb .reduce

.pairs:
    movupd xmm1, [rdi]
    movupd xmm2, [rsi]
    mulpd xmm1, xmm2
    addpd xmm0, xmm1
    add rdi, 16
    add rsi, 16
    sub rdx, 2
    cmp rdx, 2
    jae .pairs

.reduce:
    movapd xmm1, xmm0
    unpckhpd xmm1, xmm1
    addsd xmm0, xmm1
    test rdx, rdx
    jz .done

    ; Read only the final double when the length is odd.
    movsd xmm1, [rdi]
    mulsd xmm1, [rsi]
    addsd xmm0, xmm1
.done:
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
