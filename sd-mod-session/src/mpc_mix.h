#ifndef AM_MPC_MIX_H
#define AM_MPC_MIX_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Optional in older standalone suites. The integrated build links mpc_mix.c. */
int am_mpc_mix_init(uintptr_t,void*) __attribute__((weak));
int am_mpc_mix_active(void) __attribute__((weak));
int am_mpc_mix_status(void) __attribute__((weak));
int am_mpc_mix_sum(void*,void*,void*,const void*,unsigned) __attribute__((weak));
long am_mpc_mix_write(void*,const void*,unsigned long) __attribute__((weak));
void am_mpc_mix_paint(void*,void*) __attribute__((weak));
void am_mpc_mix_volume(unsigned) __attribute__((weak));
void am_mpc_mix_invalidate(void) __attribute__((weak));
#ifdef __cplusplus
}
#endif
#endif
