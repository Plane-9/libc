    .section .text.setjmp, "ax"
    .global setjmp
    .type setjmp, @function
setjmp:
    xor %esi, %esi
    .global sigsetjmp
    .type sigsetjmp, @function
sigsetjmp:
    mov %rbx, 0(%rdi)
    mov %rbp, 8(%rdi)
    mov %r12, 16(%rdi)
    mov %r13, 24(%rdi)
    mov %r14, 32(%rdi)
    mov %r15, 40(%rdi)
    lea 8(%rsp), %rdx
    mov %rdx, 48(%rdi)
    mov (%rsp), %rdx
    mov %rdx, 56(%rdi)
    jmp __save_mask /* returns 0 to the caller */
    .size setjmp, . - setjmp
    .size sigsetjmp, . - sigsetjmp

/* void __jump(env, val) */
    .section .text.__jump, "ax"
    .global __jump
    .type __jump, @function
__jump:
    mov %esi, %eax
    mov 0(%rdi), %rbx
    mov 8(%rdi), %rbp
    mov 16(%rdi), %r12
    mov 24(%rdi), %r13
    mov 32(%rdi), %r14
    mov 40(%rdi), %r15
    mov 48(%rdi), %rsp
    jmp *56(%rdi)
    .size __jump, . - __jump

    .section .note.GNU-stack, "", @progbits
