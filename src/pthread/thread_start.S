/* long __thread_start(flags, stack, tcb): the child returns from the syscall on
 * its own empty stack, so this cannot be C. */
    .section .text.__thread_start, "ax"
    .global __thread_start
    .type __thread_start, @function
__thread_start:
    sub $16, %rsi
    mov %rdx, (%rsi)
    mov $26, %eax /* RFORK */
    int $0x80
    test %rax, %rax
    jnz 1f
    xor %ebp, %ebp
    pop %rdi
    add $8, %rsp
    movabs $__pthread_entry, %rax
    call *%rax
    ud2
1:
    ret
    .size __thread_start, . - __thread_start

    .section .note.GNU-stack, "", @progbits
