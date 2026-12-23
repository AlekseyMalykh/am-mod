#ifndef AM_ARRANGE_AUDIO_WINDOW_H
#define AM_ARRANGE_AUDIO_WINDOW_H
#include <stdint.h>
#include "step_native.h"
#include "arrange_audio_edit.h"
#ifdef __cplusplus
extern "C" {
#endif
#define ARRANGE_AUDIO_WINDOWS 512u
struct arrange_audio_window {uint64_t clip,frames,first,end;int64_t start,length;unsigned source,pad;uint64_t track;uint64_t mix;unsigned frozen;
 struct pt_audio_edit edit;int64_t canonical_start,view_offset;};
int pt_arr_audio_windows(int64_t from,int64_t to,struct arrange_audio_window*,unsigned capacity,uint64_t*receipt);
int pt_arr_audio_windows_all(int64_t from,int64_t to,struct arrange_audio_window*,unsigned capacity,uint64_t*receipt);
/* Fixed capacity ARRANGE_AUDIO_WINDOWS; bounded lock-free copy. On contention
 * returns 0 and leaves caller's previous coherent snapshot untouched. */
int pt_arr_playback_gates(uint64_t epoch,uint64_t*,unsigned*count);
int am_arrange_render_window(const char*key,const int map[128],int64_t from,int64_t to,const struct arrange_audio_window*,unsigned count,uint64_t receipt,struct step_event*,unsigned capacity,unsigned*count_out,int64_t*length);
int am_arrange_render_window_mixed(const char*key,const int map[128],int64_t from,int64_t to,const struct arrange_audio_window*,unsigned count,uint64_t receipt,struct step_event*,unsigned capacity,unsigned*count_out,int64_t*length,float(*)[2]);
#ifdef __cplusplus
}
#endif
#endif
