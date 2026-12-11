.text
.align 4
.global check_tempo_get
.type check_tempo_get,%function
check_tempo_get:
    bti c
    stp x29,x30,[sp,#-32]!
    mov x29,sp
    str x2,[sp,#16]
    mov x16,x0
    mov x0,x1
    blr x16
    ldr x2,[sp,#16]
    str x0,[x2]
    ldp x29,x30,[sp],#32
    ret
.size check_tempo_get,.-check_tempo_get
.section .note.GNU-stack,"",%progbits
