#ifndef AM_FX_SLOT_PROFILE_H
#define AM_FX_SLOT_PROFILE_H
#include <stddef.h>
#include <stdint.h>
#define AM_FX_PROFILE_SLOTS 128u
/* Bit 3 of the encoded kind separates bypass work without changing the
 * seven-counter snapshot ABI or the bus/slot/effect identity fields. */
#define AM_FX_PROFILE_BYPASS 8u
#define AM_FX_PROFILE_KIND_MASK 7u
#ifdef __cplusplus
extern "C" {
#endif
#ifdef MPC_AUDIO_DSP_PROFILE
extern unsigned am_fx_profile_scope(unsigned) __attribute__((weak));
extern uint64_t am_fx_profile_begin(const float*,size_t,unsigned*) __attribute__((weak));
extern void am_fx_profile_end(unsigned,unsigned,uint32_t,size_t,unsigned,uint64_t) __attribute__((weak));
extern int am_fx_profile_read(unsigned,uint64_t[7]) __attribute__((weak));
extern uint64_t am_fx_profile_dropped(void) __attribute__((weak));
#endif
#ifdef __cplusplus
}
#endif
#endif
