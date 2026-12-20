/* long __syscall(num, a, b, c, d, e, f): C ABI to int 0x80 (rdi, rsi, rdx, r10, r8, r9). */
    .section .text.__syscall, "ax"
    .global __syscall
    .type __syscall, @function
__syscall:
    mov %rdi, %rax
    mov %rsi, %rdi
    mov %rdx, %rsi
    mov %rcx, %rdx
    mov %r8, %r10
    mov %r9, %r8
    mov 8(%rsp), %r9
    int $0x80
    ret
    .size __syscall, . - __syscall

    .section .note.GNU-stack, "", @progbits
