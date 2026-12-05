#ifndef AM_ARRANGE_AUDIO_WINDOW_H
#define AM_ARRANGE_AUDIO_WINDOW_H
#include <stdint.h>
#include "step_native.h"
#ifdef __cplusplus
extern "C" {
#endif
#define ARRANGE_AUDIO_WINDOWS 512u
struct arrange_audio_window {uint64_t clip,frames,first,end;int64_t start,length;unsigned source,pad;uint64_t track;uint64_t mix;};
int pt_arr_audio_windows(int64_t from,int64_t to,struct arrange_audio_window*,unsigned capacity,uint64_t*receipt);
int am_arrange_render_window(const char*key,const int map[128],int64_t from,int64_t to,const struct arrange_audio_window*,unsigned count,uint64_t receipt,struct step_event*,unsigned capacity,unsigned*count_out,int64_t*length);
#ifdef __cplusplus
}
#endif
#endif
