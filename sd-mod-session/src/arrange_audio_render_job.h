#ifndef AM_ARRANGE_AUDIO_RENDER_JOB_H
#define AM_ARRANGE_AUDIO_RENDER_JOB_H
#include <stdint.h>
#include "arrange_audio_window.h"
#ifdef __cplusplus
extern "C" {
#endif
// mode 0 joins selected audio, 1 saves a sample, 2 prepares a sample for a pad.
int am_arrange_audio_render_begin(const uint64_t*,unsigned,uint64_t,uint64_t,unsigned,const char*);
int am_arrange_audio_render_poll(uint64_t*,char*,unsigned,unsigned*);
void am_arrange_audio_render_cancel(void);
int pt_arr_audio_join_validate(const uint64_t*,unsigned,uint64_t,uint64_t);
struct pt_arr_audio_take;
int pt_arr_audio_join_commit(const uint64_t*,unsigned,const struct pt_arr_audio_take*,uint64_t,uint64_t,uint64_t,uint64_t*);
#ifdef __cplusplus
}
#endif
#endif
