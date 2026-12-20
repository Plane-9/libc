/* The kernel leaves argc, argv, envp and the aux pairs on the stack. */
    .section .text._start, "ax"
    .global _start
    .type _start, @function
_start:
    xor %ebp, %ebp
    mov %rsp, %rdi
    and $-16, %rsp
    movabs $__libc_start, %rax
    call *%rax
    ud2
    .size _start, . - _start

    .section .note.GNU-stack, "", @progbits
