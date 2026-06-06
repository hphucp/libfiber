/* Only follow SYSTEMV AMD64 ABI */
/* void fiber_switch(fiber *from, fiber *to) */
/* RDI = from, RSI = to */

.globl fiber_switch
fiber_switch:
    /* Save callee-saved registers*/
    pushq   %rbp
    pushq   %rbx
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15

    /* Save RSP of old fiber */
    movq    %rsp, (%rdi)

    /* Load RSP of new fiber */
    movq    (%rsi), %rsp

    /* Restore callee-saved registers */
    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %rbx
    popq    %rbp

    ret
