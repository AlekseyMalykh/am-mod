.text
.global check_arrange_music_callsite
.type check_arrange_music_callsite,%function
/* x0=clock x1=patched callsite x2=fresh live owner w3=buffer frames.
 * Test epilogue at callsite+4 restores LR from callee-saved x20. */
check_arrange_music_callsite:
 bti c
 stp x29,x30,[sp,#-48]!
 mov x29,sp
 stp x19,x20,[sp,#16]
 str x21,[sp,#32]
 mov x19,x2
 mov w21,w3
 adr x20,1f
 blr x1
1:
 ldr x21,[sp,#32]
 ldp x19,x20,[sp,#16]
 ldp x29,x30,[sp],#48
 ret
.size check_arrange_music_callsite,.-check_arrange_music_callsite
.section .note.GNU-stack,"",%progbits
