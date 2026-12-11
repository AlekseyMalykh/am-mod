/* Pinned 21481e0 getter, including its returned property pointer in x0.
 * Preserve native master/sequence selection outside Arrange. Only the value
 * returned in s0 is overridden, using an immutable control-owner snapshot. */
.text
.align 4
.global am_arrange_tempo_native
.type am_arrange_tempo_native,%function
am_arrange_tempo_native:
    bti c
    stp x29,x30,[sp,#-32]!
    mov x29,sp
    ldr x0,[x0,#0x68]
    ldrb w1,[x0,#0xa68]
    tbz w1,#0,1f
    ldr s0,[x0,#0xac0]
    add x0,x0,#0xa70
    b 2f
1:  ldr x0,[x0,#0x1c8]
    add x0,x0,#0x138
    ldr s0,[x0,#0x50]
2:  stp x0,x1,[sp,#16]
    bl am_arrange_tempo_override
    ldp x0,x1,[sp,#16]
    ldp x29,x30,[sp],#32
    ret
.size am_arrange_tempo_native,.-am_arrange_tempo_native
.section .note.GNU-stack,"",%progbits
