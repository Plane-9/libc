/* long __sleep_unless(ms, flag): a note handler that interrupts this before the syscall
 * starts it again, so this cannot be C. */
    .section .text.__sleep_unless, "ax"
    .global __sleep_unless
    .type __sleep_unless, @function
__sleep_unless:
    xor %eax, %eax
    cmpl $0, (%rsi)
    jne 1f
    mov $20, %eax /* SLEEP */
    int $0x80
    .global __sleep_unless_end
__sleep_unless_end:
1:
    ret
    .size __sleep_unless, . - __sleep_unless

    .section .note.GNU-stack, "", @progbits
