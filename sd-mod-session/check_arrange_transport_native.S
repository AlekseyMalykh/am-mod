.arch armv8.3-a
.text
/* Isolate the original player's Sequence-loop branch 213abc0..213ac9c.
 * Only its continuation 213aa70 is replaced by 'br x29' in the fixture.
 * Native getters, condition, comparison and wrap arithmetic execute intact. */
.global check_native_sequence_loop
.type check_native_sequence_loop,%function
check_native_sequence_loop:
 bti c
 paciasp
 stp x29,x30,[sp,#-96]!
 stp x19,x20,[sp,#16]
 stp x21,x22,[sp,#32]
 stp x25,x26,[sp,#48]
 stp x27,x28,[sp,#64]
 mov x19,x1
 mov x20,x2
 mov w21,wzr
 mov x22,xzr
 mov x27,xzr
 ldr x26,[x20]
 adr x29,1f
 br x0
1:
 mov x0,x25
 ldp x19,x20,[sp,#16]
 ldp x21,x22,[sp,#32]
 ldp x25,x26,[sp,#48]
 ldp x27,x28,[sp,#64]
 ldp x29,x30,[sp],#96
 autiasp
 ret
.size check_native_sequence_loop,.-check_native_sequence_loop
.text
.global check_native_event_mod
.type check_native_event_mod,%function
check_native_event_mod:
 bti c
 paciasp
 stp x29,x30,[sp,#-64]!
 stp x20,x25,[sp,#16]
 str x27,[sp,#32]
 mov x25,x1
 mov x20,x2
 adr x29,2f
 br x0
2:
 ldr x0,[x20]
 ldp x20,x25,[sp,#16]
 ldr x27,[sp,#32]
 ldp x29,x30,[sp],#64
 autiasp
 ret
.size check_native_event_mod,.-check_native_event_mod
.section .note.GNU-stack,"",%progbits
