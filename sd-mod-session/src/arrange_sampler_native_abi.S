/* Native Sampler lifecycle observation.
 * Preserve AAPCS64 arguments and original stack layout.
 * The original trampoline owns the native PAC prologue.
 */

.arch armv8.3-a
.text

.macro SAMPLER_WRAP name, observer, original
.global \name
.hidden \name
.type \name,%function
.balign 4

\name:
 bti c
 sub sp,sp,#224

 stp x0,x1,[sp,#0]
 stp x2,x3,[sp,#16]
 stp x4,x5,[sp,#32]
 stp x6,x7,[sp,#48]
 stp x8,x30,[sp,#64]

 stp q0,q1,[sp,#80]
 stp q2,q3,[sp,#112]
 stp q4,q5,[sp,#144]
 stp q6,q7,[sp,#176]

 bl \observer

 ldp q0,q1,[sp,#80]
 ldp q2,q3,[sp,#112]
 ldp q4,q5,[sp,#144]
 ldp q6,q7,[sp,#176]

 ldp x0,x1,[sp,#0]
 ldp x2,x3,[sp,#16]
 ldp x4,x5,[sp,#32]
 ldp x6,x7,[sp,#48]
 ldp x8,x30,[sp,#64]

 add sp,sp,#224

 adrp x16,:got:\original
 ldr x16,[x16,:got_lo12:\original]
 ldr x16,[x16]
 br x16

.size \name,.-\name
.endm

SAMPLER_WRAP am_sampler_init_stub, am_sampler_init_seen, am_sampler_init_original

SAMPLER_WRAP am_sampler_register_stub, am_sampler_register_seen, am_sampler_register_original

SAMPLER_WRAP am_sampler_retire_stub, am_sampler_retire_seen, am_sampler_retire_original

.section .note.GNU-stack,"",%progbits
